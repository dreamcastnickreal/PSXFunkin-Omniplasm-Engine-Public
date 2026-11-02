/*
 * funkintimconv by Regan "CuckyDev" Green
 * Converts image files to TIM files for the Friday Night Funkin' PSX port
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <zlib.h>
#include <lz4.h>
#include <lz4hc.h>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.c"

typedef union
{
	struct
	{
		unsigned short r : 5;
		unsigned short g : 5;
		unsigned short b : 5;
		unsigned short i : 1;
	} c;
	uint16_t v;
} RGBI;

/* Matches the loader's ZIM5 wrapper: an LZ4 raw block plus the original
 * size and CRC. LZ4 decodes ~10x faster than deflate on the R3000, so
 * per-frame texture uploads never stall the animation clock. Encoding
 * uses LZ4HC (slow on PC, free on PSX: same decode path as LZ4 fast). */
#define ZIM5_MAGIC 0x354D495Au /* 'ZIM5' */

static void Write32(FILE *fp, uint32_t x)
{
	fputc(x, fp); fputc(x >> 8, fp); fputc(x >> 16, fp); fputc(x >> 24, fp);
}

int main(int argc, char *argv[])
{
	//Read parameters
	if (argc < 3)
	{
		printf("usage: funkintimconv out.tim in.png\n");
		return 0;
	}
	
	const char *outpath = argv[1];
	const char *inpath = argv[2];
	
	char *txtpath = malloc(strlen(inpath) + 5);
	if (txtpath == NULL)
	{
		printf("Failed to allocate txt path\n");
		return 1;
	}
	sprintf(txtpath, "%s.txt", inpath);
	
	FILE *txtfp = fopen(txtpath, "r");
	free(txtpath);
	
	if (txtfp == NULL)
	{
		printf("Failed to open %s.txt\n", inpath);
		return 1;
	}
	
	int tex_x, tex_y, pal_x, pal_y, bpp;
	int txtread = fscanf(txtfp, "%d %d %d %d %d", &tex_x, &tex_y, &pal_x, &pal_y, &bpp);
	fclose(txtfp);
	
	if (txtread != 5)
	{
		printf("Failed to read parameters from %s.txt\n", inpath);
		return 1;
	}
	
	//Validate parameters
	int max_colour, width_shift;
	switch (bpp)
	{
		case 4:
			max_colour = 16;
			width_shift = 2;
			break;
		case 8:
			max_colour = 256;
			width_shift = 1;
			break;
		default:
			printf("Invalid bpp %d\n", bpp);
			return 1;
	}
	
	//Read image contents
	int tex_width, tex_height;
	stbi_uc *tex_data = stbi_load(inpath, &tex_width, &tex_height, NULL, 4);
	if (tex_data == NULL)
	{
		printf("Failed to read texture data from %s\n", inpath);
		return 1;
	}
	
	if (tex_width & ((1 << width_shift) - 1))
	{
		printf("Width %d can't properly be represented with bpp of %d\n", tex_width, bpp);
		stbi_image_free(tex_data);
		return 1;
	}
	
	//Convert image
	RGBI pal[256];
	int pals_i = 0;
	memset(pal, 0, sizeof(pal));
	
	size_t tex_size = ((tex_width << 1) >> width_shift) * tex_height;
	uint8_t *tex = malloc(tex_size);
	if (tex == NULL)
	{
		printf("Failed to allocate texture buffer\n");
		stbi_image_free(tex_data);
		return 1;
	}
	
	stbi_uc *tex_datap = tex_data;
	uint8_t *texp = tex;
	for (int i = tex_width * tex_height; i > 0; i--, tex_datap += 4)
	{
		//Get palette representation
		RGBI rep;
		if (tex_datap[3] & 0x80)
		{
			//Opaque
			rep.c.r = tex_datap[0] / 8;
			rep.c.g = tex_datap[1] / 8;
			rep.c.b = tex_datap[2] / 8;
			rep.c.i = 1;
		}
		else
		{
			//Transparent
			rep.c.r = 0;
			rep.c.g = 0;
			rep.c.b = 0;
			rep.c.i = 0;
		}
		
		//Get palette index
		int pal_i = 0;
		while (1)
		{
			if (pal_i >= max_colour)
			{
				printf("Image has more than %d colours\n", max_colour);
				free(tex);
				stbi_image_free(tex_data);
				return 1;
			}
			if (pal_i >= pals_i)
			{
				pal[pal_i].v = rep.v;
				pals_i++;
				break;
			}
			if (pal[pal_i].v == rep.v)
				break;
			pal_i++;
		}
		
		//Write pixel
		switch (bpp)
		{
			case 4:
				if (i & 1)
					*texp++ = *texp | (pal_i << 4);
				else
					*texp = pal_i;
				break;
			case 8:
				*texp++ = pal_i;
				break;
		}
	}
	stbi_image_free(tex_data);
	
	/* Assemble the normal TIM first, then LZ4HC-compress it. HC level 9 is
	 * slow to encode on PC but decodes exactly like fast LZ4 on PSX. */
	size_t raw_size = 8 + 12 + 2 * max_colour + 12 + tex_size;
	uint8_t *raw = malloc(raw_size);
	if (raw == NULL)
	{
		printf("Failed to allocate TIM buffer\n");
		free(tex);
		return 1;
	}
	uint8_t *p = raw;
#define PUT8(x) (*p++ = (uint8_t)(x))
#define PUT16(x) do { uint16_t _v = (uint16_t)(x); PUT8(_v); PUT8(_v >> 8); } while (0)
#define PUT32(x) do { uint32_t _v = (uint32_t)(x); PUT8(_v); PUT8(_v >> 8); PUT8(_v >> 16); PUT8(_v >> 24); } while (0)
	PUT32(0x10); PUT32(bpp == 4 ? 0x08 : 0x09);
	PUT32(12 + 2 * max_colour); PUT16(pal_x); PUT16(pal_y); PUT16(max_colour); PUT16(1);
	memcpy(p, pal, 2 * max_colour); p += 2 * max_colour;
	PUT32(12 + tex_size); PUT16(tex_x); PUT16(tex_y); PUT16(tex_width >> width_shift); PUT16(tex_height);
	memcpy(p, tex, tex_size);
#undef PUT8
#undef PUT16
#undef PUT32
	free(tex);

	int max_comp = LZ4_compressBound((int)raw_size);
	uint8_t *comp = malloc((size_t)max_comp);
	if (comp == NULL)
	{
		printf("Failed to allocate compressor\n"); free(raw); return 1;
	}
	int comp_size = LZ4_compress_HC((const char*)raw, (char*)comp, (int)raw_size, max_comp, 9);
	if (comp_size <= 0) { printf("Failed to compress TIM\n"); free(comp); free(raw); return 1; }

	//Write output
	FILE *outfp = fopen(outpath, "wb");
	if (outfp == NULL)
	{
		printf("Failed to open %s\n", outpath);
		free(comp); free(raw);
		return 1;
	}
	Write32(outfp, ZIM5_MAGIC); Write32(outfp, (uint32_t)raw_size);
	Write32(outfp, (uint32_t)comp_size); Write32(outfp, (uint32_t)crc32(0, raw, (uInt)raw_size));
	fwrite(comp, 1, (size_t)comp_size, outfp);
	free(comp); free(raw);
	
	fclose(outfp);
	
	return 0;
}
