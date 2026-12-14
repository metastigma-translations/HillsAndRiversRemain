"""Synthetic unit tests for the paired ARM Mach-O direct-call graph."""
from __future__ import annotations

import csv
import importlib.util
import io
import lzma
import struct
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_PATH = Path(__file__).parents[1] / "tools" / "inspect_macho_callgraph.py"
spec = importlib.util.spec_from_file_location("inspect_macho_callgraph", TOOL_PATH)
tool = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = tool
assert spec.loader is not None
spec.loader.exec_module(tool)


def _bl(pc: int, target: int) -> int:
    displacement = target - (pc + 8)
    if displacement % 4:
        raise ValueError("ARM BL target must be word-aligned")
    imm24 = displacement // 4
    if not -(1 << 23) <= imm24 < (1 << 23):
        raise ValueError("ARM BL target is outside signed 24-bit displacement")
    return 0xEB000000 | (imm24 & 0x00FFFFFF)


def _section(name: bytes, address: int, size: int, file_offset: int,
             flags: int = 0, reserved1: int = 0, reserved2: int = 0) -> bytes:
    return struct.pack(
        "<16s16s9I", name, b"__TEXT", address, size, file_offset, 2,
        0, 0, flags, reserved1, reserved2,
    )


def _thin_slice(subtype: int) -> bytes:
    text_address = 0x1000
    text_size = 0x100
    stub_address = 0x2000
    stub_size = 4
    segment_size = 56 + 2 * 68
    symtab_size = 24
    dysymtab_size = 80
    sizeofcmds = segment_size + symtab_size + dysymtab_size
    text_file_offset = 28 + sizeofcmds
    stub_file_offset = text_file_offset + text_size
    symbol_offset = stub_file_offset + stub_size
    strings = b"\0_objc_msgSend\0"
    string_offset = symbol_offset + 12
    indirect_offset = string_offset + len(strings)

    words = [
        _bl(0x1000, 0x1040),       # Exact N_FUN entry.
        _bl(0x1004, stub_address), # __symbol_stub4 / _objc_msgSend.
        0xE12FFF39,                # BLX r9.
        _bl(0x100C, 0x1044),       # Interior of a known function: not an edge.
        _bl(0x1010, 0x3000),       # Out-of-code target: unresolved candidate.
    ]
    text_bytes = struct.pack("<5I", *words) + bytes(text_size - 20)
    stub_bytes = b"\0\0\0\0"

    segment = struct.pack(
        "<II16s8I", tool.LC_SEGMENT, segment_size, b"__TEXT",
        text_address, 0x2000, text_file_offset, text_size + stub_size,
        7, 5, 2, 0,
    )
    segment += _section(b"__text", text_address, text_size, text_file_offset)
    segment += _section(b"__symbol_stub4", stub_address, stub_size,
                         stub_file_offset, tool.S_SYMBOL_STUBS, 0, 4)
    symtab = struct.pack(
        "<6I", tool.LC_SYMTAB, symtab_size, symbol_offset, 1,
        string_offset, len(strings),
    )
    dysymtab_values = [tool.LC_DYSYMTAB, dysymtab_size] + [0] * 18
    dysymtab_values[14] = indirect_offset
    dysymtab_values[15] = 1
    dysymtab = struct.pack("<20I", *dysymtab_values)
    header = struct.pack(
        "<IiiIIII", 0xFEEDFACE, tool.CPU_TYPE_ARM, subtype,
        2, 3, sizeofcmds, 0,
    )
    nlist = struct.pack("<IBBHI", 1, 0x01, 0, 0, 0)  # N_EXT | N_UNDF
    indirect = struct.pack("<I", 0)
    return header + segment + symtab + dysymtab + text_bytes + stub_bytes + nlist + strings + indirect


def _fat_pair() -> bytes:
    slices = [(tool.CPU_SUBTYPE_ARM_V6, _thin_slice(tool.CPU_SUBTYPE_ARM_V6)),
              (tool.CPU_SUBTYPE_ARM_V7, _thin_slice(tool.CPU_SUBTYPE_ARM_V7))]
    table_size = 8 + len(slices) * 20
    cursor = (table_size + 3) & ~3
    payload = bytearray()
    rows = []
    for subtype, blob in slices:
        offset = (cursor + 3) & ~3
        payload.extend(bytes(offset - cursor))
        rows.append((tool.CPU_TYPE_ARM, subtype, offset, len(blob), 2))
        payload.extend(blob)
        cursor = offset + len(blob)
    return struct.pack(">II", tool.FAT_MAGIC, len(rows)) + b"".join(
        struct.pack(">IIIII", *row) for row in rows
    ) + bytes(payload)


def _functions(architecture: str):
    return [
        tool.Function(architecture, 0x1000, 0x20, "_caller", "caller()", "/src/Game.mm", "/obj/Game.o"),
        tool.Function(architecture, 0x1040, 0x10, "_target", "target()", "/src/Game.mm", "/obj/Game.o"),
    ]


class ArmCallDecoderTests(unittest.TestCase):
    def test_bl_decodes_signed_pc_relative_displacement(self):
        word = _bl(0x2000, 0x1F00)
        decoded = tool.decode_arm_call(word)
        self.assertIsNotNone(decoded)
        self.assertEqual(decoded.kind, "bl")
        self.assertEqual(decoded.condition, "al")
        self.assertEqual(decoded.target, -0x108)

    def test_blx_immediate_preserves_h_bit_and_sign(self):
        positive = tool.decode_arm_call(0xFB000002)
        negative = tool.decode_arm_call(0xFBFFFFFF)
        self.assertEqual((positive.kind, positive.target), ("blx_immediate", 10))
        self.assertEqual((negative.kind, negative.target), ("blx_immediate", -2))

    def test_blx_register_reports_register_and_condition(self):
        decoded = tool.decode_arm_call(0x112FFF39)
        self.assertEqual(decoded.kind, "blx_register")
        self.assertEqual(decoded.register, "r9")
        self.assertEqual(decoded.condition, "ne")

    def test_non_link_branch_is_not_a_call(self):
        self.assertIsNone(tool.decode_arm_call(0xEA000001))


class DirectCallGraphTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.slices = tool.parse_macho(_fat_pair())

    def test_macho_stub_table_resolves_external_symbol(self):
        for slice_info in self.slices:
            self.assertEqual(slice_info.stub_targets, {0x2000: "_objc_msgSend"})
            self.assertEqual(slice_info.text.address, 0x1000)
            self.assertEqual(slice_info.text.size, 0x100)

    def test_scanner_separates_internal_stub_indirect_and_unresolved(self):
        for slice_info in self.slices:
            scan = tool.scan_slice_calls(slice_info, _functions(slice_info.architecture))
            self.assertEqual(len(scan["direct_sites"]), 2)
            self.assertEqual([x["target_kind"] for x in scan["direct_sites"]],
                             ["internal_function", "external_symbol_stub"])
            self.assertEqual(scan["direct_sites"][1]["target_symbol"], "_objc_msgSend")
            self.assertEqual(len(scan["indirect_sites"]), 1)
            self.assertEqual(scan["indirect_sites"][0]["register"], "r9")
            self.assertEqual([x["target_kind"] for x in scan["unresolved"]],
                             ["function_interior", "unresolved_outside_code"])

    def test_paired_aggregation_keeps_internal_and_stub_edges_separate(self):
        scans = {
            slice_info.architecture: tool.scan_slice_calls(slice_info, _functions(slice_info.architecture))
            for slice_info in self.slices
        }
        internal, external = tool.aggregate_edges(scans)
        indirect = tool.paired_indirect_summary(scans)
        self.assertEqual(len(internal), 1)
        self.assertEqual(len(external), 1)
        self.assertEqual((internal[0]["armv6_call_count"], internal[0]["armv7_call_count"]), (1, 1))
        self.assertEqual((external[0]["armv6_call_count"], external[0]["armv7_call_count"]), (1, 1))
        self.assertEqual((indirect[0]["armv6_call_count"], indirect[0]["armv7_call_count"]), (1, 1))
        self.assertEqual(internal[0]["parity"], "exact")
        self.assertEqual(external[0]["parity"], "exact")

    def test_callsite_csv_schema_has_unique_headers(self):
        self.assertEqual(len(tool.CALLSITE_FIELDS), len(set(tool.CALLSITE_FIELDS)))
        self.assertIn("target_symbol", tool.CALLSITE_FIELDS)
        self.assertIn("target_demangled", tool.CALLSITE_FIELDS)

    def test_external_target_metadata_does_not_overwrite_stub_symbol(self):
        flattened = tool._function_to_flat("target", None)
        self.assertNotIn("target_symbol", flattened)
        self.assertEqual(flattened["target_demangled"], "")

    def test_build_outputs_writes_clean_csv_and_preserves_external_target_symbols(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            macho_path = root / "synthetic.fat"
            catalog_path = root / "functions.csv"
            out_dir = root / "graph"
            macho_path.write_bytes(_fat_pair())
            with catalog_path.open("w", encoding="utf-8", newline="") as handle:
                writer = csv.DictWriter(handle, fieldnames=[
                    "architecture", "address_decimal", "size_bytes", "symbol_name",
                    "demangled_name", "source_path", "object_path",
                ])
                writer.writeheader()
                for architecture in ("armv6", "armv7"):
                    for function in _functions(architecture):
                        writer.writerow({
                            "architecture": function.architecture,
                            "address_decimal": function.address,
                            "size_bytes": function.size,
                            "symbol_name": function.symbol,
                            "demangled_name": function.demangled,
                            "source_path": function.source_path,
                            "object_path": function.object_path,
                        })
            disassembly_paths = {}
            disassembly = "\n".join([
                "1000:\t00 00 00 eb\tbl\t0x1040",
                "1004:\tfd 03 00 eb\tbl\t0x2000",
                "1008:\t39 ff 2f e1\tblx\tr9",
                "100c:\t0c 00 00 eb\tbl\t0x1044",
                "1010:\tfa 07 00 eb\tbl\t0x3000",
            ]) + "\n"
            for architecture in ("armv6", "armv7"):
                path = root / f"{architecture}.disasm.txt"
                path.write_text(disassembly, encoding="utf-8")
                disassembly_paths[architecture] = path
            manifest = tool.build_outputs(macho_path, catalog_path, out_dir, disassembly_paths)
            self.assertEqual(manifest["counts_by_architecture"]["armv6"]["direct_call_sites_total"], 2)
            self.assertEqual(manifest["counts_by_architecture"]["armv6"]["indirect_blx_register_sites"], 1)
            callsite_raw = lzma.decompress((out_dir / "FUNCTION_CALL_SITES_ARMV6_ARMV7.csv.xz").read_bytes()).decode()
            headers = next(csv.reader(io.StringIO(callsite_raw)))
            rows = list(csv.DictReader(io.StringIO(callsite_raw)))
            self.assertEqual(len(headers), len(set(headers)))
            external = [row for row in rows if row["target_kind"] == "external_symbol_stub"]
            self.assertEqual(len(external), 2)
            self.assertEqual({row["target_symbol"] for row in external}, {"_objc_msgSend"})
            self.assertEqual({row["target_demangled"] for row in external}, {""})
            self.assertTrue(manifest["paired_graph_parity"]["internal_edge_keys_and_multiplicity_match"])
            self.assertTrue(manifest["disassembly_validation"]["armv6"]["all_call_instruction_pcs_match"])
            self.assertEqual(manifest["disassembly_validation"]["armv7"]["bl_blx_instruction_count"], 5)

    def test_disassembly_crosscheck_rejects_missing_call_site(self):
        scan = {"direct_sites": [{"pc": 0x1000}], "indirect_sites": [], "unresolved": []}
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "missing.disasm.txt"
            path.write_text("1004:\t00 00 00 eb\tbl\t0x1010\n", encoding="utf-8")
            with self.assertRaisesRegex(tool.MachOError, "PC mismatch"):
                tool.validate_disassembly_call_sites(path, scan)


if __name__ == "__main__":
    unittest.main()
