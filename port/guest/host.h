// What the game (compiled to wasm) asks from the program around it. Implemented in port/host/host.cpp.
#pragma once
#define HOST(n) extern "C" __attribute__((import_module("host"), import_name(#n)))
HOST(h_screen) void h_screen(void* pixels, int w, int h, int pitch, void* palette);   // the host shows this memory every frame
HOST(h_event) int h_event(int* out);            // 1 = out holds message, wparam, lparam
HOST(h_wait) void h_wait(int ms);
HOST(h_time) unsigned h_time(void);
HOST(h_cursor) void h_cursor(int* xy);
HOST(h_set_cursor) void h_set_cursor(int x, int y);
HOST(h_font) int h_font(const char* face, int height, int weight, int* metrics);   // metrics: ascent, descent, average width
HOST(h_glyph) int h_glyph(int font, int ch, int* box, unsigned char* bits, int max);   // box: w, h, x, y; returns the advance
HOST(h_snd_new) int h_snd_new(void* data, int size, int channels, int rate, int bits);
HOST(h_snd_play) void h_snd_play(int id, int loop);
HOST(h_snd_stop) void h_snd_stop(int id);
HOST(h_snd_set) void h_snd_set(int id, int volume, int pan, int rate);
HOST(h_snd_busy) int h_snd_busy(int id);
HOST(h_snd_free) void h_snd_free(int id);
HOST(h_file_play) int h_file_play(const char* path, int volume);   // speech and music files, one at a time per kind
HOST(h_file_stop) void h_file_stop(void);
HOST(h_file_busy) int h_file_busy(void);
HOST(h_find) int h_find(const char* pattern, int index, char* name, int* info);   // info: size, attributes, time
HOST(h_log) void h_log(const char* text);
HOST(h_keyboard) void h_keyboard(int show, const char* text);
HOST(h_quit) void h_quit(void);
HOST(h_arrow) void h_arrow(int show);   // the Windows arrow is drawn by the host; the in-game cursors are drawn by the game
HOST(h_music) int h_music(int op, const char* path, int value);   // MIDI: 0 open, 1 play, 2 stop, 3 pause, 4 volume 0-10000, 5 position ms, 6 go to ms. A finished tune posts MM_MCINOTIFY
