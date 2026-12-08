/* Safer saves (Game > Save file): the write the save chip flushes is made
 * atomic (a temporary file, flushed to the disk, renamed over the save), the
 * game's own save format untouched. While it is on, every save the game
 * writes also lands as a rolling copy in save-backups/ (the newest ten
 * kept), and Game > Save file > Roll back offers them back. runtime/
 * safe_save.c is the whole feature. */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* The switch (settings.ini's safe_saves, off by default while experimental;
 * off means the write path of before, byte for byte). */
void safe_save_set(int on);
int  safe_save_enabled(void);

/* Write a whole file so that it is either all there or not at all: a
 * temporary file next to it, every byte handed to the operating system, then
 * one rename over the target. 1 written, 0 nothing was changed (and no
 * temporary file is left). */
int  safe_save_write(const char* path, const uint8_t* buf, uint32_t size);

/* A rolling copy of a save image in dir (created if missing):
 * "<stem>-auto-YYYYMMDD-HHMMSS.sav", written the same atomic way; the newest
 * ten of these automatic copies are kept (the player's own backups —
 * exports, slot copies — are never touched by the rotation). 1 the copy was
 * made, -1 it failed. */
int  safe_save_snapshot(const char* dir, const char* stem, const uint8_t* img, uint32_t size);

/* The autosave: called once a frame with the save image the game holds.
 * When the image has stopped changing for three seconds and differs from
 * the last copy made, one snapshot is taken. Returns 1 when it took one. */
int  safe_save_tick(uint64_t now_ms, const char* path, const uint8_t* img, uint32_t size);

/* The rolling copies made so far, newest first (the player's own files are
 * left out: only the -auto- ones are listed). Returns how many, each a whole
 * relative path ("dir/name") in out. */
int  safe_save_list(const char* dir, char out[][300], int max);

/* How many automatic copies are kept. */
#define SAFE_SAVE_KEEP 10
