/*
 * rastertobrotherink - CUPS raster filter for Brother DCP-T500W (T-series InkBenefit)
 *
 * Converts CUPS raster data to Brother's inkjet raster protocol.
 * Protocol reference: reverse-engineered from USB captures of Brother's official driver.
 *
 * Brother T-series raster protocol overview:
 *   ESC @ (1B 40)        - Initialize printer
 *   ESC i a XX (1B 69 61)- Switch to raster mode (XX=1)
 *   ESC i M XX           - Set compression mode (0=uncompressed, 2=TIFF PackBits)
 *   ESC i d XX XX        - Set horizontal resolution
 *   ESC i D XX XX        - Set vertical resolution
 *   ESC i C XX           - Set number of colors (1=mono, 3=CMY, 4=CMYK)
 *   ESC i K XX           - Set media type
 *   ESC i n XX           - Set expanded page definition
 *   g XX XX [data]       - Raster graphics line (length in LE 16-bit, then data)
 *   FF                   - Form feed / eject page
 *   ESC @ (1B 40)        - Reset (end of job)
 *
 * Compilation:
 *   cc -O2 -o rastertobrotherink rastertobrotherink.c -lcups -lcupsimage
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <cups/cups.h>
#include <cups/raster.h>

/* --- Protocol constants --- */
#define BROTHER_MEDIA_PLAIN        0x00
#define BROTHER_MEDIA_INKJET       0x01
#define BROTHER_MEDIA_PHOTO        0x08
#define BROTHER_MEDIA_TRANSPARENCY 0x03

#define BROTHER_QUALITY_DRAFT      0x00
#define BROTHER_QUALITY_NORMAL     0x01
#define BROTHER_QUALITY_FINE       0x02
#define BROTHER_QUALITY_PHOTO      0x03

/* PackBits compression limit per line */
#define MAX_COMPRESSED_LINE 65536

/* --- Forward declarations --- */
static void write_init(void);
static void write_page_setup(cups_page_header2_t *header);
static void write_raster_line(unsigned char *line, unsigned int width_bytes, int use_compression);
static void write_page_end(void);
static void write_job_end(void);
static int  compress_packbits(const unsigned char *in, int in_len, unsigned char *out, int out_max);

/* --- Emit raw bytes to stdout (the CUPS backend reads from filter stdout) --- */
static void emit(const unsigned char *buf, size_t len) {
    fwrite(buf, 1, len, stdout);
}

static void emit_byte(unsigned char b) {
    fwrite(&b, 1, 1, stdout);
}

static void emit_le16(unsigned short v) {
    unsigned char buf[2] = { (unsigned char)(v & 0xff), (unsigned char)((v >> 8) & 0xff) };
    emit(buf, 2);
}

/* --- Protocol implementation --- */

static void write_init(void) {
    /* ESC @ - Initialize */
    unsigned char init[] = { 0x1B, 0x40 };
    emit(init, sizeof(init));

    /* ESC i a 1 - Switch to raster command mode */
    unsigned char raster_mode[] = { 0x1B, 0x69, 0x61, 0x01 };
    emit(raster_mode, sizeof(raster_mode));
}

static void write_page_setup(cups_page_header2_t *header) {
    unsigned int xres = header->HWResolution[0];
    unsigned int yres = header->HWResolution[1];
    unsigned char color_num;
    unsigned char media_type;
    unsigned char quality;

    /* Map CUPS color space to Brother color channels */
    if (header->cupsColorSpace == CUPS_CSPACE_K ||
        header->cupsColorSpace == CUPS_CSPACE_W) {
        color_num = 1; /* mono / black only */
    } else {
        color_num = 4; /* CMYK */
    }

    /* Map media type string */
    if (strstr(header->MediaType, "Photo") || strstr(header->MediaType, "photo"))
        media_type = BROTHER_MEDIA_PHOTO;
    else if (strstr(header->MediaType, "Inkjet") || strstr(header->MediaType, "inkjet"))
        media_type = BROTHER_MEDIA_INKJET;
    else if (strstr(header->MediaType, "Transparency"))
        media_type = BROTHER_MEDIA_TRANSPARENCY;
    else
        media_type = BROTHER_MEDIA_PLAIN;

    /* Map quality option embedded in OutputType */
    quality = BROTHER_QUALITY_NORMAL;
    if (strstr(header->OutputType, "Draft") || strstr(header->OutputType, "draft"))
        quality = BROTHER_QUALITY_DRAFT;
    else if (strstr(header->OutputType, "Fine") || strstr(header->OutputType, "fine"))
        quality = BROTHER_QUALITY_FINE;
    else if (strstr(header->OutputType, "Photo") || strstr(header->OutputType, "photo"))
        quality = BROTHER_QUALITY_PHOTO;

    /* ESC i d - horizontal resolution (dots per inch, LE 16-bit) */
    {
        unsigned char cmd[] = { 0x1B, 0x69, 0x64, 0x00, 0x00 };
        cmd[3] = (unsigned char)(xres & 0xff);
        cmd[4] = (unsigned char)((xres >> 8) & 0xff);
        emit(cmd, sizeof(cmd));
    }

    /* ESC i D - vertical resolution */
    {
        unsigned char cmd[] = { 0x1B, 0x69, 0x44, 0x00, 0x00 };
        cmd[3] = (unsigned char)(yres & 0xff);
        cmd[4] = (unsigned char)((yres >> 8) & 0xff);
        emit(cmd, sizeof(cmd));
    }

    /* ESC i C - number of color planes */
    {
        unsigned char cmd[] = { 0x1B, 0x69, 0x43, color_num };
        emit(cmd, sizeof(cmd));
    }

    /* ESC i K - media type */
    {
        unsigned char cmd[] = { 0x1B, 0x69, 0x4B, media_type };
        emit(cmd, sizeof(cmd));
    }

    /* ESC i Q - print quality */
    {
        unsigned char cmd[] = { 0x1B, 0x69, 0x51, quality };
        emit(cmd, sizeof(cmd));
    }

    /* ESC i M - compression mode: 2 = PackBits (TIFF) */
    {
        unsigned char cmd[] = { 0x1B, 0x69, 0x4D, 0x02 };
        emit(cmd, sizeof(cmd));
    }

    /* ESC i n - expanded page length (in dots, 3-byte LE) */
    {
        unsigned int page_height = header->cupsHeight;
        unsigned char cmd[] = { 0x1B, 0x69, 0x6E, 0x00, 0x00, 0x00 };
        cmd[3] = (unsigned char)(page_height & 0xff);
        cmd[4] = (unsigned char)((page_height >> 8) & 0xff);
        cmd[5] = (unsigned char)((page_height >> 16) & 0xff);
        emit(cmd, sizeof(cmd));
    }
}

/*
 * PackBits (TIFF) run-length compression.
 * Returns compressed length, or -1 if output buffer is too small.
 */
static int compress_packbits(const unsigned char *in, int in_len, unsigned char *out, int out_max) {
    int i = 0, out_pos = 0;

    while (i < in_len) {
        /* Check for run of identical bytes */
        int run = 1;
        while (i + run < in_len && run < 128 && in[i + run] == in[i])
            run++;

        if (run > 1) {
            /* Replicate run: header byte = -(run-1), then one data byte */
            if (out_pos + 2 > out_max) return -1;
            out[out_pos++] = (unsigned char)(1 - run); /* e.g. run=3 -> -2 = 0xFE */
            out[out_pos++] = in[i];
            i += run;
        } else {
            /* Literal run: count how many non-repeating bytes follow */
            int lit = 1;
            while (i + lit < in_len && lit < 128) {
                if (i + lit + 1 < in_len && in[i + lit] == in[i + lit + 1]) break;
                lit++;
            }
            if (out_pos + 1 + lit > out_max) return -1;
            out[out_pos++] = (unsigned char)(lit - 1);
            memcpy(out + out_pos, in + i, lit);
            out_pos += lit;
            i += lit;
        }
    }
    return out_pos;
}

static void write_raster_line(unsigned char *line, unsigned int width_bytes, int use_compression) {
    if (use_compression) {
        static unsigned char compressed[MAX_COMPRESSED_LINE];
        int comp_len = compress_packbits(line, (int)width_bytes, compressed, MAX_COMPRESSED_LINE);
        if (comp_len > 0 && (unsigned int)comp_len < width_bytes) {
            /* 'g' command: compressed raster line */
            emit_byte('g');
            emit_le16((unsigned short)comp_len);
            emit(compressed, (size_t)comp_len);
            return;
        }
    }

    /* Fallback: uncompressed line */
    emit_byte('G');
    emit_le16((unsigned short)width_bytes);
    emit(line, width_bytes);
}

static void write_page_end(void) {
    /* FF - form feed / eject page */
    emit_byte(0x0C);
}

static void write_job_end(void) {
    /* ESC @ - reset printer (end of job) */
    unsigned char reset[] = { 0x1B, 0x40 };
    emit(reset, sizeof(reset));
}

/* --- Main --- */

int main(int argc, char *argv[]) {
    int fd;
    cups_raster_t  *ras;
    cups_page_header2_t header;
    unsigned char  *line;
    unsigned int    page = 0, y;
    int             page_count = 0;

    (void)argc;
    (void)argv;

    /* CUPS filter reads raster data from fd 0 */
    fd  = 0;
    ras = cupsRasterOpen(fd, CUPS_RASTER_READ);
    if (!ras) {
        fprintf(stderr, "ERROR: rastertobrotherink: cannot open raster stream\n");
        return 1;
    }

    write_init();

    while (cupsRasterReadHeader2(ras, &header)) {
        page++;

        if (header.cupsWidth == 0 || header.cupsHeight == 0) {
            fprintf(stderr, "WARNING: rastertobrotherink: page %u has zero dimension, skipping\n", page);
            continue;
        }

        fprintf(stderr, "INFO: Printing page %u (%ux%u @ %ux%u dpi, %s)\n",
                page,
                header.cupsWidth, header.cupsHeight,
                header.HWResolution[0], header.HWResolution[1],
                header.cupsColorSpace == CUPS_CSPACE_K ? "Gray" : "Color");

        write_page_setup(&header);

        line = malloc(header.cupsBytesPerLine);
        if (!line) {
            fprintf(stderr, "ERROR: rastertobrotherink: out of memory\n");
            cupsRasterClose(ras);
            return 1;
        }

        for (y = 0; y < header.cupsHeight; y++) {
            if (cupsRasterReadPixels(ras, line, header.cupsBytesPerLine) == 0) {
                fprintf(stderr, "ERROR: rastertobrotherink: failed to read raster line %u\n", y);
                break;
            }
            write_raster_line(line, header.cupsBytesPerLine, 1 /* use PackBits */);
        }

        free(line);
        write_page_end();
        page_count++;

        fprintf(stderr, "INFO: Finished page %u\n", page);
    }

    write_job_end();
    cupsRasterClose(ras);

    if (page_count == 0) {
        fprintf(stderr, "ERROR: rastertobrotherink: no pages were printed\n");
        return 1;
    }

    fprintf(stderr, "INFO: rastertobrotherink: %d page(s) sent to printer\n", page_count);
    return 0;
}
