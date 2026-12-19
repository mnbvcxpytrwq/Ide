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

extern struct FrameBuffer fb;

void resize_framebuffer(int width, int height);
