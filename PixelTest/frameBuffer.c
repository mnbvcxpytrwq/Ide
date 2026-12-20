#include "frameBuffer.h"

struct FrameBuffer frameBuffer = {
    .pixels = NULL,
    .width = 800,
    .height = 600
};

void resize_framebuffer(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    frameBuffer.width = width;
    frameBuffer.height = height;

    if (frameBuffer.pixels)
        VirtualFree(frameBuffer.pixels, 0, MEM_RELEASE);

    frameBuffer.pixels = (uint32_t *)VirtualAlloc(
        0, frameBuffer.width * frameBuffer.height * sizeof(uint32_t),
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

    frameBuffer.bitmap_info.bmiHeader.biSize = sizeof(frameBuffer.bitmap_info.bmiHeader);
    frameBuffer.bitmap_info.bmiHeader.biWidth = frameBuffer.width;
    frameBuffer.bitmap_info.bmiHeader.biHeight = -frameBuffer.height;
    frameBuffer.bitmap_info.bmiHeader.biPlanes = 1;
    frameBuffer.bitmap_info.bmiHeader.biBitCount = 32;
    frameBuffer.bitmap_info.bmiHeader.biCompression = BI_RGB;
}
