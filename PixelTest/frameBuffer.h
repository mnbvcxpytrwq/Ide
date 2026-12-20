#pragma once

#include <windows.h>
#include <stdint.h>

struct FrameBuffer
{
    uint32_t *pixels;
    int width;
    int height;
    BITMAPINFO bitmap_info;
};

extern struct FrameBuffer frameBuffer;

void resizeFramebuffer(int width, int height);
