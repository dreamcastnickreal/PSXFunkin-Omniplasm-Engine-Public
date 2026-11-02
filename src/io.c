/*
  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at http://mozilla.org/MPL/2.0/.
*/

#include "io.h"

#include "mem.h"
#include "audio.h"
#include "main.h"
#include "stage.h"
#include "minf.h"

#define IO_ZIM4_MAGIC 0x344D495Au /* 'ZIM4' */
#define IO_ZAR4_MAGIC 0x3452415Au /* 'ZAR4' */

static u32 IO_ReadLE32(const u8 *p)
{
	return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static u32 IO_Crc32(const u8 *data, u32 len)
{
	u32 crc = 0xFFFFFFFFu;
	while (len--)
	{
		crc ^= *data++;
		for (u8 bit = 0; bit < 8; bit++)
			crc = (crc >> 1) ^ (0xEDB88320u & (u32)-(s32)(crc & 1));
	}
	return crc ^ 0xFFFFFFFFu;
}

/* Inflate the raw-DEFLATE wrapper emitted by the old funkinarcpak.
 * New ARCs are uncompressed containers of packed TIMs and standalone
 * packed TIMs stay compressed in RAM: Gfx_LoadTex inflates one TIM on
 * demand so a 958KB character stays a few hundred KB resident. Only
 * legacy ZAR4 whole-ARC blobs are inflated here; packed TIMs pass
 * through untouched. */
static IO_Data IO_UnpackAsset(IO_Data raw, u32 raw_size)
{
	u8 *src = (u8*)raw;
	u32 magic, out_size, comp_size, crc;
	u8 *out;
	Minf *inf;
	u32 i;
	if (raw == NULL || raw_size < 16)
		return raw;
	magic = IO_ReadLE32(src);
	if (magic != IO_ZAR4_MAGIC)
		return raw;
	out_size = IO_ReadLE32(src + 4);
	comp_size = IO_ReadLE32(src + 8);
	crc = IO_ReadLE32(src + 12);
	/* No upper limit on the inflated size; oversized or corrupt claims
	 * fail at allocation or CRC time. The comp_size bound stays: it guards
	 * the input buffer, not the output amount. */
	if (out_size == 0 || comp_size == 0 || comp_size > raw_size - 16)
		goto corrupt;
	out = Mem_Alloc(out_size);
	inf = Mem_Alloc(sizeof(Minf));
	if (out == NULL || inf == NULL)
	{
		if (out != NULL) Mem_Free(out);
		if (inf != NULL) Mem_Free(inf);
		goto corrupt;
	}
	Minf_Init(inf, src + 16, comp_size, out_size);
	for (i = 0; i < out_size; i++)
	{
		int b = Minf_Get(inf);
		if (b < 0) { Mem_Free(inf); Mem_Free(out); goto corrupt; }
		out[i] = (u8)b;
	}
	if (Minf_Get(inf) >= 0 || !Minf_Done(inf) || IO_Crc32(out, out_size) != crc)
	{
		Mem_Free(inf); Mem_Free(out); goto corrupt;
	}
	Mem_Free(inf);
	Mem_Free(raw);
	return (IO_Data)out;

corrupt:
	Mem_Free(raw);
	sprintf(error_msg, "[IO] corrupt compressed asset");
	ErrorLock();
	return NULL;
}

//IO functions
static boolean io_xa_resume_pending = false;
static s32 io_xa_resume_seconds = 0;
static u8 io_asset_batch_depth = 0;

#define IO_FILE_CACHE_COUNT 16
#define IO_FILE_CACHE_PATH  64
typedef struct
{
	boolean valid;
	s8 disc;
	char path[IO_FILE_CACHE_PATH];
	CdlFILE file;
} IO_FileCacheEntry;

static IO_FileCacheEntry io_file_cache[IO_FILE_CACHE_COUNT];
static u8 io_file_cache_next = 0;
extern int currentDisc;

static boolean IO_ShouldPreserveSongXA(void)
{
	return gameloop == GameLoop_Stage &&
		stage.state == StageState_Play &&
		stage.chart_data != NULL &&
		stage.note_scroll >= 0 &&
		!stage.movie_is_playing &&
		!stage.paused &&
		Audio_PlayingXA();
}

static void IO_TryResumeSongXA(void)
{
	if (io_asset_batch_depth != 0)
		return;

	if (!io_xa_resume_pending)
		return;

	io_xa_resume_pending = false;

	if (gameloop != GameLoop_Stage ||
		stage.state != StageState_Play ||
		stage.chart_data == NULL ||
		stage.note_scroll < 0 ||
		stage.movie_is_playing ||
		stage.paused)
		return;

	if (stage.music_disc_active == 1)
		Audio_PlayXA_TrackDisc1((XA_Track1)stage.music_track_active, 0x40, stage.music_channel_active, false, io_xa_resume_seconds);
	else if (stage.music_disc_active == 2)
		Audio_PlayXA_TrackDisc2((XA_Track2)stage.music_track_active, 0x40, stage.music_channel_active, false, io_xa_resume_seconds);
	else if (stage.music_disc_active == 3)
		Audio_PlayXA_TrackDisc3((XA_Track3)stage.music_track_active, 0x40, stage.music_channel_active, false, io_xa_resume_seconds);
	else if (stage.music_disc_active == 4)
		Audio_PlayXA_TrackDisc4((XA_Track4)stage.music_track_active, 0x40, stage.music_channel_active, false, io_xa_resume_seconds);
	else
		return;

	Audio_ChannelXA(stage.music_channel_active);

	{
		fixed_t audio_time = (fixed_t)Audio_TellXA_Milli() - stage.offset;
		if (audio_time < 0)
			audio_time = 0;
		stage.interp_ms = (fixed_t)(((s64)audio_time * FIXED_UNIT) / 1000);
		stage.interp_time = 0;
		stage.song_time = (io_xa_resume_seconds << FIXED_SHIFT);
	}

	stage.swap_grace_frames = 30;
}
void IO_Init(void)
{
	//Initialize CD IO
	CdInit();
	memset(io_file_cache, 0, sizeof(io_file_cache));
	io_file_cache_next = 0;
	io_asset_batch_depth = 0;
}

void IO_BeginAssetBatch(void)
{
	io_asset_batch_depth++;
}

void IO_EndAssetBatch(boolean resume_xa)
{
	if (io_asset_batch_depth == 0)
		return;

	io_asset_batch_depth--;
	if (io_asset_batch_depth != 0)
		return;

	if (resume_xa)
		IO_TryResumeSongXA();
	else
		io_xa_resume_pending = false;
}

void IO_Quit(void)
{
	
}

//Drop every cached file location. Must be called across a disc swap:
//entries are tagged with the old currentDisc, so without this the new
//disc is never actually probed and the old disc keeps "matching".
void IO_ClearFileCache(void)
{
	memset(io_file_cache, 0, sizeof(io_file_cache));
	io_file_cache_next = 0;
}

boolean IO_ExistFile(const char* path)
{
	CdlFILE file;

	/* Optional/conditional assets participate in the same per-disc cache as
	 * normal reads, so every song benefits even when it probes before loading. */
	for (u8 i = 0; i < IO_FILE_CACHE_COUNT; i++)
	{
		IO_FileCacheEntry *entry = &io_file_cache[i];
		if (entry->valid && entry->disc == currentDisc && strcmp(entry->path, path) == 0)
			return true;
	}

	if (!CdSearchFile(&file, (char*)path))
		return false;

	{
		IO_FileCacheEntry *entry = &io_file_cache[io_file_cache_next++ % IO_FILE_CACHE_COUNT];
		entry->valid = true;
		entry->disc = currentDisc;
		strncpy(entry->path, path, IO_FILE_CACHE_PATH - 1);
		entry->path[IO_FILE_CACHE_PATH - 1] = '\0';
		entry->file = file;
	}
	return true;
}

void IO_FindFile(CdlFILE *file, const char *path)
{
	if (!io_xa_resume_pending && IO_ShouldPreserveSongXA())
	{
		io_xa_resume_seconds = (s32)(stage.song_time >> FIXED_SHIFT);
		if (io_xa_resume_seconds < 0)
			io_xa_resume_seconds = 0;
		io_xa_resume_pending = true;
	}

	// File searches and reads share the drive with XA.
	Audio_StopXA();

	for (u8 i = 0; i < IO_FILE_CACHE_COUNT; i++)
	{
		IO_FileCacheEntry *entry = &io_file_cache[i];
		if (entry->valid && entry->disc == currentDisc && strcmp(entry->path, path) == 0)
		{
			*file = entry->file;
			goto prepare_read;
		}
	}

	printf("[IO_FindFile] Searching for %s\n", path);
	if (!CdSearchFile(file, (char*)path))
	{
		sprintf(error_msg, "[IO_FindFile] %s not found", path);
		ErrorLock();
		return;
	}

	{
		IO_FileCacheEntry *entry = &io_file_cache[io_file_cache_next++ % IO_FILE_CACHE_COUNT];
		entry->valid = true;
		entry->disc = currentDisc;
		strncpy(entry->path, path, IO_FILE_CACHE_PATH - 1);
		entry->path[IO_FILE_CACHE_PATH - 1] = '\0';
		entry->file = *file;
	}

prepare_read:
	return;
}

void IO_SeekFile(CdlFILE *file)
{
	//Seek to file position
	CdControlB(CdlSeekL, (u8*)&file->pos, NULL);
}

IO_Data IO_ReadFile(CdlFILE *file)
{
	//Read file then sync
	IO_Data buffer = IO_AsyncReadFile(file);
	CdReadSync(0, NULL);
	IO_TryResumeSongXA();
	return IO_UnpackAsset(buffer, file->size);
}

IO_Data IO_AsyncReadFile(CdlFILE *file)
{
	
	//Get number of sectors for the file
	size_t sects = (file->size + IO_SECT_SIZE - 1) / IO_SECT_SIZE;
	
	//Allocate a buffer for the file
	size_t size;
	IO_Data buffer = (IO_Data)Mem_Alloc(size = (IO_SECT_SIZE * sects));
	if (buffer == NULL)
	{
		sprintf(error_msg, "[IO_AsyncReadFile] Malloc (size %X) fail", size);
		ErrorLock();
		return NULL;
	}
	
	//Read file
	CdControl(CdlSetloc, (u8*)&file->pos, NULL);
	CdRead(sects, buffer, CdlModeSpeed);
	return buffer;
}

IO_Data IO_FinishAsyncReadFile(CdlFILE *file, IO_Data buffer)
{
	CdReadSync(0, NULL);
	IO_TryResumeSongXA();
	return IO_UnpackAsset(buffer, file->size);
}

IO_Data IO_Read(const char *path)
{
	printf("[IO_Read] Reading file %s\n", path);
	
	//Search for file
	CdlFILE file;
	IO_FindFile(&file, path);
	
	//Read file then sync
	IO_Data buffer = IO_AsyncReadFile(&file);
	CdReadSync(0, NULL);
	IO_TryResumeSongXA();
	return IO_UnpackAsset(buffer, file.size);
}

IO_Data IO_AsyncRead(const char *path)
{
	printf("[IO_ReadAsync] Reading file %s\n", path);
	
	//Search for file
	CdlFILE file;
	IO_FindFile(&file, path);
	
	//Read file
	return IO_AsyncReadFile(&file);
}

boolean IO_IsSeeking(void)
{
	CdControl(CdlNop, NULL, NULL);
	return (CdStatus() & (CdlStatSeek)) != 0;
}

boolean IO_IsReading(void)
{
	CdControl(CdlNop, NULL, NULL);
	return (CdStatus() & (CdlStatSeek | CdlStatRead)) != 0;
}
