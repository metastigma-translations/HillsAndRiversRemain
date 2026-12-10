#include "../../core/resources/pvr_texture.hpp"
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
using namespace hills_and_rivers::resources;
namespace {
bool expect(bool ok,const std::string& msg){
    if(!ok) { std::cerr<<"[FAIL] "<<msg<<'\n'; }
    return ok;
}
void put32(std::vector<std::uint8_t>& b,std::size_t o,std::uint32_t v){
    for(unsigned i=0;i<4;++i)b[o+i]=static_cast<std::uint8_t>(v>>(8u*i));
}
std::vector<std::uint8_t> pvr(PvrPixelFormat f,std::uint32_t w,std::uint32_t h,
                              std::uint32_t n,std::uint32_t alpha=0,
                              std::size_t tail=0){
    std::vector<std::uint8_t>b(kPvrV2HeaderSize+n+tail,0);
    put32(b,4,h);put32(b,8,w);b[0x10]=static_cast<std::uint8_t>(f);
    put32(b,0x14,n);put32(b,0x28,alpha);put32(b,0x2c,kPvrV2Magic);return b;
}
std::uint64_t fullMipBytes(PvrPixelFormat f,std::uint32_t w,std::uint32_t h){
    std::uint64_t total=0;
    for(;;){
        const std::uint64_t x=f==PvrPixelFormat::rgbaPvrtc2Bpp?w>>3u:w>>2u;
        const std::uint64_t y=h>>2u;
        total+=(x<2?2:x)*(y<2?2:y)*8u;
        if(w==1u&&h==1u)break;
        w=w>1u?w>>1u:1u;h=h>1u?h>>1u:1u;
    }
    return total;
}
bool testFormatsAndHeaderOffsets(){
    const auto a=pvr(PvrPixelFormat::rgbaPvrtc2Bpp,16,8,32);
    const auto b=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,16,8,64);
    const auto x=parsePvrTexture(a.data(),a.size()),y=parsePvrTexture(b.data(),b.size());
    return expect(x&&y,"formats 24 and 25 parse")
        &&expect(x.texture.glInternalFormat==kGlCompressedRgbaPvrtc2BppV1Img
              &&y.texture.glInternalFormat==kGlCompressedRgbaPvrtc4BppV1Img,
                 "format bytes map to native RGBA PVRTC GL constants")
        &&expect(x.texture.width==16&&x.texture.height==8
              &&y.texture.width==16&&y.texture.height==8,
                 "dimensions come from v2 offsets +8/+4");
}
bool testMinimumPvrtcBlockSizes(){
    const auto a=pvr(PvrPixelFormat::rgbaPvrtc2Bpp,8,4,32);
    const auto b=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,8,4,32);
    const auto x=parsePvrTexture(a.data(),a.size()),y=parsePvrTexture(b.data(),b.size());
    return expect(x&&y&&x.texture.mipLevels[0].payloadSize==32
                  &&y.texture.mipLevels[0].payloadSize==32,
                  "both formats use minimum 2x2 PVRTC block footprint");
}
bool testMipChainInferredFromPayload(){
    constexpr std::uint32_t w=64,h=32;
    const auto payload=static_cast<std::uint32_t>(
        fullMipBytes(PvrPixelFormat::rgbaPvrtc4Bpp,w,h));
    const auto b=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,w,h,payload);
    auto parsed=parsePvrTexture(b.data(),b.size());
    if(!expect(static_cast<bool>(parsed),"complete mip chain parses with header mip-count left zero"))return false;
    std::uint64_t cursor=0;std::uint32_t ew=w,eh=h;
    for(std::size_t i=0;i<parsed.texture.mipLevelCount;++i){
        const auto&m=parsed.texture.mipLevels[i];
        const std::uint64_t x=(ew>>2u)<2?2:ew>>2u,y=(eh>>2u)<2?2:eh>>2u;
        const std::uint64_t size=x*y*8u;
        if(!expect(m.width==ew&&m.height==eh&&m.payloadOffset==cursor
                   &&m.payloadSize==size,"mip dimensions, sizes and offsets follow native halving"))return false;
        cursor+=size;ew=ew>1?ew>>1u:1u;eh=eh>1?eh>>1u:1u;
    }
    return expect(cursor==payload&&parsed.texture.uploadedPayloadSize==payload,
                  "computed mip payload matches declared compressed byte count");
}
bool testAlphaMaskAndTrailingBytes(){
    const auto b=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,8,4,32,0xff000000u,7);
    const auto x=parsePvrTexture(b.data(),b.size());
    return expect(x&&x.texture.rawAlphaMask==0xff000000u&&x.texture.alphaMaskPresent,
                  "raw alpha mask and nonzero state are retained")
        &&expect(x.texture.trailingPayloadBytes==7,"unused trailing bytes remain visible");
}
bool testHeaderMagicAndFormatFailures(){
    std::vector<std::uint8_t> shortHeader(51,0);
    auto badMagic=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,8,4,32);put32(badMagic,0x2c,0);
    auto badFormat=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,8,4,32);badFormat[0x10]=26;
    return expect(parsePvrTexture(nullptr,52).status==PvrTextureStatus::null_input,"null rejected")
        &&expect(parsePvrTexture(shortHeader.data(),shortHeader.size()).status==PvrTextureStatus::header_truncated,"short header rejected")
        &&expect(parsePvrTexture(badMagic.data(),badMagic.size()).status==PvrTextureStatus::invalid_magic,"PVR! required")
        &&expect(parsePvrTexture(badFormat.data(),badFormat.size()).status==PvrTextureStatus::unsupported_pixel_format,"unknown format rejected");
}
bool testPayloadAndDimensionBounds(){
    auto shortData=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,64,32,128);shortData.resize(52+127);
    const auto zeroData=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,64,32,0);
    auto zeroWidth=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,8,4,32);put32(zeroWidth,8,0);
    return expect(parsePvrTexture(shortData.data(),shortData.size()).status==PvrTextureStatus::payload_truncated,"truncated payload rejected")
        &&expect(parsePvrTexture(zeroData.data(),zeroData.size()).status==PvrTextureStatus::invalid_payload_size,"zero data size rejected")
        &&expect(parsePvrTexture(zeroWidth.data(),zeroWidth.size()).status==PvrTextureStatus::zero_dimension,"zero dimension rejected");
}
bool testSixteenLevelLimit(){
    const auto b=pvr(PvrPixelFormat::rgbaPvrtc4Bpp,65536,65536,
                     std::numeric_limits<std::uint32_t>::max());
    return expect(parsePvrTexture(b.data(),b.size()).status==PvrTextureStatus::mip_level_limit_exceeded,
                  "mip layouts beyond the native 16-entry table are bounded");
}
}
int main(){
    const bool ok=testFormatsAndHeaderOffsets()&&testMinimumPvrtcBlockSizes()
        &&testMipChainInferredFromPayload()&&testAlphaMaskAndTrailingBytes()
        &&testHeaderMagicAndFormatFailures()&&testPayloadAndDimensionBounds()
        &&testSixteenLevelLimit();
    if(!ok)return 1;
    std::cout<<"[PASS] 7 PVR texture parser test groups\n";return 0;
}
