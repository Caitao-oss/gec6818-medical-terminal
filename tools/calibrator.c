/*
 * calibrator.c - 5-point touch calibration probe for gslX680 evdev panels
 *
 * Draws 5 numbered red dots on the framebuffer (ARGB8888, LVGL LV_COLOR_DEPTH 32),
 * watches /dev/input/event0 and records the RAW coordinate of each press in
 * visual order 1..5 (number is drawn next to each dot).
 * Debounce: presses closer than 400ms or within 15 units of the previous
 * accepted press are ignored (double-tap / jitter safe).
 *
 * Usage (on the board):  ./calibrator > /tmp/calib.log 2>&1 &
 * Output: /tmp/calib.txt  (one line per tap: "k rawx rawy")
 */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <linux/fb.h>
#include <linux/input.h>

#define FB_PATH   "/dev/fb0"
#define EVDEV_PATH "/dev/input/event0"
#define PTS 5
#define DEBOUNCE_MS 400
#define MIN_TAP_DIST 15

static const int px[PTS] = { 40, 760, 760, 40, 400 };   /* 1 TL, 2 TR, 3 BR, 4 BL, 5 C */
static const int py[PTS] = { 40, 40, 440, 440, 240 };

/* 3x5 digits, 1..5, drawn 4x scaled in white next to each dot */
static const unsigned char digits[5][5] = {
    {0b010, 0b110, 0b010, 0b010, 0b111},   /* 1 */
    {0b111, 0b001, 0b111, 0b100, 0b111},   /* 2 */
    {0b111, 0b001, 0b111, 0b001, 0b111},   /* 3 */
    {0b101, 0b101, 0b111, 0b001, 0b001},   /* 4 */
    {0b111, 0b100, 0b111, 0b001, 0b111},   /* 5 */
};

static unsigned char *fb;
static long stride;
static int bpp;

static void putpx(int x, int y, unsigned int color)
{
    unsigned long off = (unsigned long)y * stride + (unsigned long)x * 4;
    if(bpp == 32) {
        *((unsigned int *)(fb + off)) = color;
    }
    else {
        unsigned short c = (unsigned short)(((color >> 16) & 0xF800) |
                                            ((color >> 13) & 0x07E0) |
                                            ((color >> 3) & 0x001F));
        *((unsigned short *)(fb + off)) = c;
    }
}

static void draw_dot(int cx, int cy, int r, unsigned int color)
{
    for(int dy = -r; dy <= r; dy++)
        for(int dx = -r; dx <= r; dx++)
            if(dx * dx + dy * dy <= r * r)
                putpx(cx + dx, cy + dy, color);
}

static void draw_digit(int idx)
{
    for(int row = 0; row < 5; row++)
        for(int col = 0; col < 3; col++)
            if(digits[idx][row] & (1 << (2 - col)))
                for(int yy = 0; yy < 4; yy++)
                    for(int xx = 0; xx < 4; xx++)
                        putpx(px[idx] - 30 + col * 4 + xx,
                              py[idx] - 12 + row * 4 + yy, 0xFFFFFFFF);
}

long long now_ms(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

int main(void)
{
    int fbfd = open(FB_PATH, O_RDWR);
    if(fbfd < 0) { perror("fb"); return 1; }
    struct fb_fix_screeninfo fi;
    struct fb_var_screeninfo vi;
    if(ioctl(fbfd, FBIOGET_FSCREENINFO, &fi) < 0 ||
       ioctl(fbfd, FBIOGET_VSCREENINFO, &vi) < 0) { perror("fb ioctl"); return 1; }
    stride = fi.line_length;
    bpp = vi.bits_per_pixel;
    fb = mmap(NULL, (size_t)stride * vi.yres_virtual, PROT_READ | PROT_WRITE,
              MAP_SHARED, fbfd, 0);
    if(fb == MAP_FAILED) { perror("mmap"); return 1; }
    fprintf(stderr, "bpp=%d stride=%ld yv=%u\n", bpp, stride, vi.yres_virtual);

    /* Background: dark gray (opaque) */
    for(int y = 0; y < 480; y++)
        for(int x = 0; x < 800; x++)
            putpx(x, y, 0xFF404040);
    for(int k = 0; k < PTS; k++) {
        draw_dot(px[k], py[k], 12, 0xFFFF0000);   /* red, numbered */
        draw_digit(k);
    }

    int evfd = open(EVDEV_PATH, O_RDONLY | O_NONBLOCK);
    if(evfd < 0) { perror("evdev"); return 1; }

    FILE *out = fopen("/tmp/calib.txt", "w");
    if(!out) { perror("calib.txt"); return 1; }

    int done = 0, ax = 0, ay = 0, lax = -9999, lay = -9999;
    long long last_ms = 0;
    printf("READY: tap numbered dots 1..5 in order\n");
    fflush(stdout);

    while(done < PTS) {
        struct input_event ev;
        ssize_t r = read(evfd, &ev, sizeof(ev));
        if(r > 0) {
            if(ev.type == EV_ABS) {
                if(ev.code == ABS_X) ax = ev.value;
                else if(ev.code == ABS_Y) ay = ev.value;
            }
            else if(ev.type == EV_KEY && ev.code == BTN_TOUCH) {
                /* Record on RELEASE: position events (ABS X/Y) for the gsl
                 * chip are delivered during the touch, so by release time the
                 * last seen (ax, ay) is the finger position. */
                if(ev.value == 0) {
                    long long t = now_ms();
                    if(t - last_ms < DEBOUNCE_MS) continue;         /* double tap */
                    if(abs(ax - lax) < MIN_TAP_DIST && abs(ay - lay) < MIN_TAP_DIST)
                        continue;                                   /* same point */
                    last_ms = t; lax = ax; lay = ay;
                    fprintf(out, "%d %d %d\n", done + 1, ax, ay);
                    fflush(out);
                    printf("tap %d accepted: raw=(%d,%d) dot=(%d,%d)\n",
                           done + 1, ax, ay, px[done], py[done]);
                    fflush(stdout);
                    draw_dot(px[done], py[done], 12, 0xFF00FF00);   /* green */
                    done++;
                }
                else {
                    printf("press ...\n");
                    fflush(stdout);
                }
            }
        }
        else if(r < 0) {
            usleep(2000);
        }
    }
    fclose(out);
    printf("DONE %d taps saved to /tmp/calib.txt\n", done);
    fflush(stdout);
    return 0;
}
