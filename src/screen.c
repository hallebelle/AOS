/* Framebuffer test, rotated 180 degrees for the Miyoo panel. */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include <linux/fb.h>
#include <sys/ioctl.h>
#include <sys/mman.h>

void screen_test(void) {
    int fd = open("/dev/fb0", O_RDWR); struct fb_var_screeninfo v; struct fb_fix_screeninfo x;
    if (fd < 0 || ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &x)) { puts("no framebuffer"); return; }
    int W = v.xres, H = v.yres, bpp = v.bits_per_pixel / 8;
    printf("fb %dx%d %dbpp yoffset=%d\n", W, H, bpp * 8, v.yoffset);
    uint8_t *m = mmap(0, x.smem_len, PROT_READ|PROT_WRITE, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED || (bpp != 2 && bpp != 4)) return;
    int gh = W * 320 / 480, top = (H - gh) / 2;
    for (int y = 0; y < H; y++) for (int i = 0; i < W; i++) {
        uint32_t c = 0x000000;
        if (y >= top && y < top + gh) c = 0x303030;
        if (y >= top && y < top + 60 && i < 60) c = 0xff0000;          /* red: TOP LEFT */
        if (y >= top + gh - 60 && y < top + gh && i >= W - 60) c = 0x0000ff; /* blue: bottom right */
        uint8_t *p = m + (v.yoffset + H - 1 - y) * x.line_length + (W - 1 - i + v.xoffset) * bpp;
        if (bpp == 4) *(uint32_t *)p = 0xff000000 | c;
        else *(uint16_t *)p = ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 0x1f);
    }
    sleep(8); munmap(m, x.smem_len); close(fd);
}
