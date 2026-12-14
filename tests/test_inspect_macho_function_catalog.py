"""Synthetic Mach-O/STABS tests for inspect_macho_function_catalog."""
from __future__ import annotations
import gzip, importlib.util, lzma, struct, sys, tempfile, unittest
from pathlib import Path
TOOL_PATH = Path(__file__).parents[1] / "tools" / "inspect_macho_function_catalog.py"
spec = importlib.util.spec_from_file_location("inspect_macho_function_catalog", TOOL_PATH)
tool = importlib.util.module_from_spec(spec); sys.modules[spec.name] = tool
assert spec.loader is not None
spec.loader.exec_module(tool)

def _build_slice(subtype, functions, source_path="/src/Game.mm"):
    strings=bytearray(b"\0"); nlists=[]
    def add(value):
        offset=len(strings); strings.extend(value.encode()+b"\0"); return offset
    nlists.extend([(add(source_path),tool.N_SO,0,0,0),(add("/build/Game.o"),tool.N_OSO,0,0,0)])
    for name,address,size in functions:
        nlists.extend([(add(name),tool.N_FUN,1,0,address),(0,tool.N_FUN,0,0,size)])
    segment_size=124; symtab_size=24; commands=segment_size+symtab_size
    symbol_offset=28+commands; string_offset=symbol_offset+len(nlists)*12
    header=struct.pack("<IiiIIII",tool.MH_MAGIC,tool.CPU_TYPE_ARM,subtype,2,2,commands,0)
    seg=bytearray(segment_size); struct.pack_into("<II",seg,0,tool.LC_SEGMENT,segment_size)
    seg[8:14]=b"__TEXT"; struct.pack_into("<IIIIIIII",seg,24,0x1000,0x200,0,0,7,5,1,0)
    seg[56:62]=b"__text"; seg[72:78]=b"__TEXT"; struct.pack_into("<II",seg,88,0x1000,0x200)
    symtab=struct.pack("<IIIIII",tool.LC_SYMTAB,symtab_size,symbol_offset,len(nlists),string_offset,len(strings))
    return header+bytes(seg)+symtab+b"".join(struct.pack("<IBBHI",*r) for r in nlists)+bytes(strings)

def _fat(*slices):
    table=8+len(slices)*20; cursor=(table+3)&~3; rows=[]; payload=bytearray()
    for subtype,blob in slices:
        aligned=(cursor+3)&~3; payload.extend(b"\0"*(aligned-cursor))
        rows.append((tool.CPU_TYPE_ARM,subtype,aligned,len(blob),2)); payload.extend(blob); cursor=aligned+len(blob)
    return struct.pack(">II",tool.FAT_MAGIC,len(slices))+b"".join(struct.pack(">IIIII",*r) for r in rows)+bytes(payload)

class CatalogTests(unittest.TestCase):
    def test_extracts_and_pairs_architectures(self):
        data=_fat((6,_build_slice(6,[("__Z3fooi",0x1010,0x20),("-[Game tick]",0x1030,0x10)])),(9,_build_slice(9,[("__Z3fooi",0x1010,0x24),("-[Game tick]",0x1034,0x10)])))
        infos,rows=tool.extract_function_catalog(data); pair=tool.validate_paired_slices(rows,[i.architecture for i in infos])
        self.assertEqual(pair["paired_functions"],2); self.assertEqual(pair["function_size_differences"],1)
        self.assertEqual({r.source_path for r in rows},{"/src/Game.mm"}); self.assertEqual({r.object_path for r in rows},{"/build/Game.o"})
    def test_rejects_out_of_text_span(self):
        data=_fat((6,_build_slice(6,[("bad",0x11f0,0x20)])),(9,_build_slice(9,[("bad",0x11f0,0x20)])))
        with self.assertRaisesRegex(tool.MachOError,"escapes __text"): tool.extract_function_catalog(data)
    def test_rejects_unpaired_start(self):
        blob=bytearray(_build_slice(6,[("ok",0x1010,0x10)])); so=28+124
        sym,n,st,ss=struct.unpack_from("<IIII",blob,so+8); del blob[sym+(n-1)*12:sym+n*12]
        struct.pack_into("<I",blob,so+12,n-1); struct.pack_into("<I",blob,so+16,st-12)
        with self.assertRaisesRegex(tool.MachOError,"no matching size"): tool.extract_function_catalog(bytes(blob))
    def test_requires_both_slices(self):
        with self.assertRaisesRegex(tool.MachOError,"expected paired"): tool.validate_paired_slices([],["armv6"])
    def test_demangles_itanium_when_available(self):
        r=tool.FunctionRecord("armv7",12,9,0x1010,16,"__Z3fooi","__Z3fooi","/src/Game.mm","/build/Game.o")
        got=tool.demangle_symbols([r])[0]
        if tool.shutil.which("c++filt") or tool.shutil.which("llvm-cxxfilt"): self.assertEqual(got.demangled_name,"foo(int)")
    def test_rejects_overlap(self):
        a=tool.FunctionRecord("armv7",12,9,0x1000,32,"a","a","s","o"); b=tool.FunctionRecord("armv7",12,9,0x1010,16,"b","b","s","o")
        with self.assertRaisesRegex(tool.MachOError,"overlapping"): tool.validate_non_overlapping_functions([a,b])
    def test_gzip_and_xz_are_deterministic(self):
        data=_fat((6,_build_slice(6,[("__Z3fooi",0x1010,0x20)])),(9,_build_slice(9,[("__Z3fooi",0x1010,0x24)])))
        _,rows=tool.extract_function_catalog(data)
        with tempfile.TemporaryDirectory() as d:
            for suffix,decode in [(".gz",gzip.decompress),(".xz",lzma.decompress)]:
                p=Path(d)/("catalog.csv"+suffix); tool.write_catalog_csv(p,rows); first=p.read_bytes()
                tool.write_catalog_csv(p,rows); self.assertEqual(p.read_bytes(),first)
                self.assertEqual(len(decode(first).decode().splitlines()),3)

if __name__=="__main__": unittest.main()
