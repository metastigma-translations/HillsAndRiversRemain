#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace hills_and_rivers::resources {

inline constexpr std::size_t kPvrV2HeaderSize=52;
inline constexpr std::size_t kPvrV2MipLevelLimit=16;
inline constexpr std::uint32_t kPvrV2Magic=0x21525650u;
inline constexpr std::uint32_t kGlCompressedRgbaPvrtc2BppV1Img=0x8C03u;
inline constexpr std::uint32_t kGlCompressedRgbaPvrtc4BppV1Img=0x8C02u;

enum class PvrPixelFormat : std::uint8_t { rgbaPvrtc2Bpp=24, rgbaPvrtc4Bpp=25 };
enum class PvrTextureStatus {
    success, null_input, header_truncated, invalid_magic, unsupported_pixel_format,
    zero_dimension, invalid_payload_size, mip_level_limit_exceeded,
    payload_truncated, size_overflow
};

struct PvrMipLevel {
    std::uint32_t width{0}, height{0};
    std::uint64_t payloadOffset{0}, payloadSize{0};
};

struct PvrTextureView {
    PvrPixelFormat pixelFormat{PvrPixelFormat::rgbaPvrtc4Bpp};
    std::uint32_t glInternalFormat{kGlCompressedRgbaPvrtc4BppV1Img};
    std::uint32_t width{0}, height{0}, declaredPayloadSize{0}, rawAlphaMask{0};
    bool alphaMaskPresent{false};
    std::array<PvrMipLevel,kPvrV2MipLevelLimit> mipLevels{};
    std::size_t mipLevelCount{0};
    std::uint64_t uploadedPayloadSize{0}, trailingPayloadBytes{0};
};

struct PvrTextureParseResult {
    PvrTextureStatus status{PvrTextureStatus::null_input};
    PvrTextureView texture{};
    [[nodiscard]] explicit operator bool() const noexcept {
        return status==PvrTextureStatus::success;
    }
};

namespace pvr_detail {
[[nodiscard]] inline std::uint32_t readLe32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0])
        | (static_cast<std::uint32_t>(p[1])<<8u)
        | (static_cast<std::uint32_t>(p[2])<<16u)
        | (static_cast<std::uint32_t>(p[3])<<24u);
}
[[nodiscard]] inline bool checkedMultiply(std::uint64_t a,std::uint64_t b,
                                           std::uint64_t& out) noexcept {
    if(a && b>std::numeric_limits<std::uint64_t>::max()/a) return false;
    out=a*b; return true;
}
[[nodiscard]] inline bool checkedAdd(std::uint64_t a,std::uint64_t b,
                                      std::uint64_t& out) noexcept {
    if(b>std::numeric_limits<std::uint64_t>::max()-a) return false;
    out=a+b; return true;
}
[[nodiscard]] inline std::uint64_t levelSize(PvrPixelFormat f,
    std::uint32_t w,std::uint32_t h,bool& valid) noexcept {
    const std::uint64_t x=f==PvrPixelFormat::rgbaPvrtc2Bpp?(w>>3u):(w>>2u);
    const std::uint64_t y=h>>2u;
    std::uint64_t blocks=0,bytes=0;
    valid=checkedMultiply(x<2u?2u:x,y<2u?2u:y,blocks)
        && checkedMultiply(blocks,8u,bytes);
    return valid?bytes:0u;
}
} // namespace pvr_detail

// Bounded non-owning parser for the exact legacy PVR v2 subset used by PVRLoader.
// The source buffer must outlive the returned view; compressed pixels are not decoded.
[[nodiscard]] inline PvrTextureParseResult parsePvrTexture(
    const std::uint8_t* bytes,std::size_t byteCount) noexcept {
    PvrTextureParseResult r{};
    if(!bytes){r.status=PvrTextureStatus::null_input;return r;}
    if(byteCount<kPvrV2HeaderSize){r.status=PvrTextureStatus::header_truncated;return r;}
    if(pvr_detail::readLe32(bytes+0x2Cu)!=kPvrV2Magic){
        r.status=PvrTextureStatus::invalid_magic;return r;
    }
    const auto fmt=bytes[0x10u];
    if(fmt!=24u && fmt!=25u){
        r.status=PvrTextureStatus::unsupported_pixel_format;return r;
    }
    PvrTextureView t{};
    t.pixelFormat=static_cast<PvrPixelFormat>(fmt);
    t.glInternalFormat=fmt==24u?kGlCompressedRgbaPvrtc2BppV1Img:
                                      kGlCompressedRgbaPvrtc4BppV1Img;
    t.height=pvr_detail::readLe32(bytes+0x04u);
    t.width=pvr_detail::readLe32(bytes+0x08u);
    t.declaredPayloadSize=pvr_detail::readLe32(bytes+0x14u);
    t.rawAlphaMask=pvr_detail::readLe32(bytes+0x28u);
    t.alphaMaskPresent=t.rawAlphaMask!=0u;
    if(!t.width||!t.height){r.status=PvrTextureStatus::zero_dimension;return r;}
    if(!t.declaredPayloadSize){r.status=PvrTextureStatus::invalid_payload_size;return r;}

    const std::uint64_t supplied=static_cast<std::uint64_t>(byteCount-kPvrV2HeaderSize);
    std::uint32_t w=t.width,h=t.height;
    std::uint64_t uploaded=0;
    while(uploaded<t.declaredPayloadSize && t.mipLevelCount<kPvrV2MipLevelLimit){
        bool valid=false;
        const auto level=pvr_detail::levelSize(t.pixelFormat,w,h,valid);
        if(!valid){r.status=PvrTextureStatus::size_overflow;return r;}
        std::uint64_t next=0;
        if(!pvr_detail::checkedAdd(uploaded,level,next)){
            r.status=PvrTextureStatus::size_overflow;return r;
        }
        auto& m=t.mipLevels[t.mipLevelCount++];
        m.width=w;m.height=h;m.payloadOffset=uploaded;m.payloadSize=level;
        uploaded=next;
        w=w>1u?w>>1u:1u; h=h>1u?h>>1u:1u;
    }
    if(uploaded<t.declaredPayloadSize){
        r.status=PvrTextureStatus::mip_level_limit_exceeded;return r;
    }
    if(supplied<t.declaredPayloadSize || uploaded>supplied){
        r.status=PvrTextureStatus::payload_truncated;return r;
    }
    t.uploadedPayloadSize=uploaded;
    t.trailingPayloadBytes=supplied-uploaded;
    r.status=PvrTextureStatus::success;r.texture=t;return r;
}

} // namespace hills_and_rivers::resources
