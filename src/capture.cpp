#include "capture.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

struct BmpHeader {
    uint32_t fileSize;
    uint32_t reserved;
    uint32_t dataOffset;
    uint32_t headerSize;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression;
    uint32_t imageSize;
    int32_t xPixelsPerMeter;
    int32_t yPixelsPerMeter;
    uint32_t colorsUsed;
    uint32_t colorsImportant;
};

#pragma pack(push, 1)
struct FileHeader {
    uint16_t type;
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offBits;
};

struct InfoHeader {
    uint32_t size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression;
    uint32_t sizeImage;
    int32_t xPelsPerMeter;
    int32_t yPelsPerMeter;
    uint32_t clrUsed;
    uint32_t clrImportant;
};
#pragma pack(pop)

}  // namespace

bool captureFramebufferBMP(unsigned int fbo, int width, int height, const char* path) {
    std::vector<unsigned char> rgba((size_t)width * height * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    int rowBytes = width * 3;
    int pad = (4 - (rowBytes % 4)) % 4;
    int stride = rowBytes + pad;

    FileHeader fh{};
    fh.type = 0x4D42;
    fh.offBits = sizeof(FileHeader) + sizeof(InfoHeader);
    fh.size = fh.offBits + (uint32_t)(stride * height);

    InfoHeader ih{};
    ih.size = sizeof(InfoHeader);
    ih.width = width;
    ih.height = height;   // bottom-up, matching glReadPixels
    ih.planes = 1;
    ih.bitCount = 24;
    ih.compression = 0;
    ih.sizeImage = (uint32_t)(stride * height);

    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    std::fwrite(&fh, sizeof(fh), 1, f);
    std::fwrite(&ih, sizeof(ih), 1, f);

    std::vector<unsigned char> row(stride, 0);
    for (int y = 0; y < height; ++y) {
        const unsigned char* src = rgba.data() + (size_t)y * width * 4;
        for (int x = 0; x < width; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        std::fwrite(row.data(), 1, row.size(), f);
    }
    std::fclose(f);
    return true;
}
