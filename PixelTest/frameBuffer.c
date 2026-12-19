#include "frameBuffer.h"

struct FrameBuffer fb = {
    .pixels = NULL,
    .width = 800,
    .height = 600
};

void resize_framebuffer(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    fb.width = width;
    fb.height = height;

    if (fb.pixels)
        VirtualFree(fb.pixels, 0, MEM_RELEASE);

    fb.pixels = (uint32_t *)VirtualAlloc(
        0, fb.width * fb.height * sizeof(uint32_t),
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

    fb.bitmap_info.bmiHeader.biSize = sizeof(fb.bitmap_info.bmiHeader);
    fb.bitmap_info.bmiHeader.biWidth = fb.width;
    fb.bitmap_info.bmiHeader.biHeight = -fb.height;
    fb.bitmap_info.bmiHeader.biPlanes = 1;
    fb.bitmap_info.bmiHeader.biBitCount = 32;
    fb.bitmap_info.bmiHeader.biCompression = BI_RGB;
}
