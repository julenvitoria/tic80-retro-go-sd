/* What the vendored engine still calls but this core does not build.

   The PNG and GIF readers and zlib are not built (tools/vendor_tic80.py):
   tools/tic_prep.py turns every cart -- a .png cart, one with zipped code,
   a text project -- into a plain .tic first, so cart.c never meets a
   chunk that needs them. Should one get here anyway, the chunk is left
   empty rather than the core stopping: a cover image (CHUNK_COVER_DEP)
   is not needed to play, and zipped code would show as no code. */
#include <stdlib.h>
#include <string.h>

#include "tic.h"
#include "tools.h"
#include "ext/png.h"
#include "ext/gif.h"

png_buffer png_create(s32 size)
{
    png_buffer b = { .data = malloc((size_t)size), .size = size };
    if (!b.data) b.size = 0;
    return b;
}

png_buffer png_decode(png_buffer buf)
{
    (void)buf;
    return (png_buffer){ .data = NULL, .size = 0 };
}

png_buffer png_encode(png_buffer cover, png_buffer cart)
{
    (void)cover; (void)cart;
    return (png_buffer){ .data = NULL, .size = 0 };
}

png_img png_read(png_buffer buf, png_buffer *chunk)
{
    (void)buf; (void)chunk;
    return (png_img){ 0 };
}

png_buffer png_write(png_img src, png_buffer cart)
{
    (void)src; (void)cart;
    return (png_buffer){ .data = NULL, .size = 0 };
}

gif_image *gif_read_data(const void *buffer, int size)
{
    (void)buffer; (void)size;
    return NULL;
}

void gif_close(gif_image *image) { (void)image; }

/* fft() and vqt() analyse what a microphone hears: there is none, so the
   spectrum is silence (upstream's ext/fft.c and ext/vqt.c, not built, do the
   same when no capture device opens) */
#define SILENT_FFT(name) double name(tic_mem *m, s32 a, s32 b) { (void)m; (void)a; (void)b; return 0; }
#define SILENT_VQT(name) double name(tic_mem *m, s32 bin) { (void)m; (void)bin; return 0; }
SILENT_FFT(tic_api_fft) SILENT_FFT(tic_api_ffts) SILENT_FFT(tic_api_fftr) SILENT_FFT(tic_api_fftrs)
SILENT_VQT(tic_api_vqt) SILENT_VQT(tic_api_vqts) SILENT_VQT(tic_api_vqtr) SILENT_VQT(tic_api_vqtrs)
SILENT_VQT(tic_api_vqtw) SILENT_VQT(tic_api_vqtsw) SILENT_VQT(tic_api_vqtrw) SILENT_VQT(tic_api_vqtrsw)

u32 tic_tool_unzip(void *dest, s32 destSize, const void *source, s32 size)
{
    (void)dest; (void)destSize; (void)source; (void)size;
    return 0;
}

u32 tic_tool_zip(void *dest, s32 destSize, const void *source, s32 size)
{
    (void)dest; (void)destSize; (void)source; (void)size;
    return 0;
}
