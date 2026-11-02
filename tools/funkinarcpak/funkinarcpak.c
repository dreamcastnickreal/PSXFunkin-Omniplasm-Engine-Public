/*
 * funkinarcpak by Regan "CuckyDev" Green
 * Packs files into a single archive for the Friday Night Funkin' PSX port
*/

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <zlib.h>
#include <lz4.h>

#define ZIM4_MAGIC 0x344D495Au /* 'ZIM4' (legacy deflate TIM) */
#define ZIM5_MAGIC 0x354D495Au /* 'ZIM5' (LZ4 TIM) */

static uint32_t Read32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
		((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* TIMs stay compressed inside the ARC so the game can keep the ARC
 * compressed in RAM and inflate a single TIM on demand in Gfx_LoadTex.
 * Validate the wrapper here (full decode + CRC) to catch corrupt assets
 * at build time, but keep the compressed bytes in the output. Accepts
 * legacy ZIM4 (deflate) and current ZIM5 (LZ4) TIMs. */
static int ValidateTIM(uint8_t *data, uint32_t size)
{
	uint32_t magic, raw_size, comp_size, crc;
	if (size < 16)
		return 1; /* not compressed: stored as-is */
	magic = Read32(data);
	if (magic != ZIM4_MAGIC && magic != ZIM5_MAGIC)
		return 1; /* not compressed: stored as-is */
	raw_size = Read32(data + 4);
	comp_size = Read32(data + 8);
	crc = Read32(data + 12);
	if (raw_size == 0 || comp_size == 0 || comp_size > size - 16)
		return 0;
	if (magic == ZIM5_MAGIC)
	{
		uint8_t *raw = malloc(raw_size);
		int got;
		if (raw == NULL)
			return 0;
		got = LZ4_decompress_safe((const char*)data + 16, (char*)raw, (int)comp_size, (int)raw_size);
		if (got != (int)raw_size || crc32(0, raw, raw_size) != crc)
		{
			free(raw);
			return 0;
		}
		free(raw);
		return 1;
	}
	{
		z_stream zs;
		uint8_t *raw = malloc(raw_size);
		if (raw == NULL)
			return 0;
		memset(&zs, 0, sizeof(zs));
		if (inflateInit2(&zs, -15) != Z_OK) { free(raw); return 0; }
		zs.next_in = data + 16; zs.avail_in = comp_size;
		zs.next_out = raw; zs.avail_out = raw_size;
		if (inflate(&zs, Z_FINISH) != Z_STREAM_END || zs.total_out != raw_size ||
			crc32(0, raw, raw_size) != crc)
		{
			inflateEnd(&zs); free(raw); return 0;
		}
		inflateEnd(&zs);
		free(raw);
		return 1;
	}
}

int main(int argc, char *argv[])
{
	//Make sure the correct parameters have been given
	if (argc < 3)
	{
		printf("usage: funkinarcpak out ...\n");
		return 0;
	}
	
	//Allocate directory
	typedef struct
	{
		char name[12];
		uint32_t pos;
		uint32_t size;
		uint8_t *data;
	} Pkg_Directory;
	
	Pkg_Directory *dir = malloc(sizeof(Pkg_Directory) * (argc - 2));
	if (dir == NULL)
	{
		printf("Failed to allocate directory\n");
		return 1;
	}
	
	//Read files and fill directory
	Pkg_Directory *dirp = dir;
	for (int i = 2; i < argc; i++, dirp++)
	{
		//Open file
		FILE *in = fopen(argv[i], "rb");
		if (in == NULL)
		{
			printf("Failed to open %s\n", argv[i]);
			for (int j = 2; j < i; j++)
				free(dir[j - 2].data);
			free(dir);
			return 1;
		}
		
		//Read file
		fseek(in, 0, SEEK_END);
		dirp->size = ftell(in);
		dirp->data = malloc(dirp->size);
		if (dirp->data == NULL)
		{
			printf("Failed to allocate file buffer\n");
			fclose(in);
			for (int j = 2; j < i; j++)
				free(dir[j - 2].data);
			free(dir);
			return 1;
		}
		fseek(in, 0, SEEK_SET);
		fread(dirp->data, dirp->size, 1, in);
		fclose(in);
		if (!ValidateTIM(dirp->data, dirp->size))
		{
			printf("Corrupt compressed TIM %s\n", argv[i]);
			free(dirp->data);
			for (int j = 2; j < i; j++) free(dir[j - 2].data);
			free(dir);
			return 1;
		}
	}
	
	//Set directory positions
	dirp = dir;
	dirp->pos = 16 * (argc - 2);
	dirp++;
	
	for (int i = 3; i < argc; i++, dirp++)
		dirp->pos = (dirp[-1].pos + dirp[-1].size + 0xF) & ~0xF;
	
	/* Write the ARC uncompressed: directory + compressed TIM blobs as-is
	 * (16-byte file alignment preserved). The runtime keeps this form in
	 * RAM and inflates one TIM at a time in Gfx_LoadTex, so a 958KB
	 * character stays a few hundred KB resident instead of fully inflated. */
	size_t raw_size = dir[argc - 3].pos + dir[argc - 3].size;
	uint8_t *raw = calloc(1, raw_size);
	if (raw == NULL)
	{
		printf("Failed to allocate archive buffer\n");
		for (int i = 0; i < argc - 2; i++) free(dir[i].data);
		free(dir);
		return 1;
	}

	//Write directory
	dirp = dir;
	for (int i = 2; i < argc; i++, dirp++)
	{
		//Cut path
		char *path = argv[i];
		
		char *cuts = path;
		cuts += strlen(cuts);
		while (cuts != (path - 1) && *cuts != '/' && *cuts != '\\') cuts--;
		cuts++;
		
		//Write directory
		if (strlen(cuts) > 12)
		{
			printf("Asset %s name is longer than 12 characters and will be truncated\n", cuts);
			memcpy(raw + (i - 2) * 16, cuts, 12);
		}
		else
		{
			memcpy(raw + (i - 2) * 16, cuts, strlen(cuts));
		}
		raw[(i - 2) * 16 + 12] = (uint8_t)dirp->pos;
		raw[(i - 2) * 16 + 13] = (uint8_t)(dirp->pos >> 8);
		raw[(i - 2) * 16 + 14] = (uint8_t)(dirp->pos >> 16);
		raw[(i - 2) * 16 + 15] = (uint8_t)(dirp->pos >> 24);
	}
	
	//Write file data
	dirp = dir;
	for (int i = 2; i < argc; i++, dirp++)
	{
		memcpy(raw + dirp->pos, dirp->data, dirp->size);
		free(dirp->data);
	}
	free(dir);

	FILE *out = fopen(argv[1], "wb");
	if (out == NULL) { printf("Failed to open %s\n", argv[1]); free(raw); return 1; }
	fwrite(raw, 1, raw_size, out);
	free(raw);
	fclose(out);
	
	return 0;
}
