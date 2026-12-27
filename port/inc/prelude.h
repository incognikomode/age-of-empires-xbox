// Included before every file of the game: makes the wasm compiler look enough like the old Windows one.
#pragma once
#define WIN32 1
#define _WIN32 1
#define _WIN32_WINNT 0x0601
#define _INTEGRAL_MAX_BITS 64
#define NO_STRICT 1
#define _X86_ 1
#define _M_IX86 500
#define _MT 1
#define _SIZE_T_DEFINED
#define WIN32_LEAN_AND_MEAN 1
#define EXCEPTION_DISPOSITION int
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#include <wchar.h>
#include <sys/time.h>
#include <sys/stat.h>
#define _FILE_DEFINED
#define _O_RDONLY 0
#define _O_WRONLY 1
#define _O_RDWR 2
#define _O_APPEND 8
#define _O_CREAT 0x100
#define _O_TRUNC 0x200
#define _O_EXCL 0x400
#define _O_TEXT 0x4000
#define _O_BINARY 0x8000
#undef S_IREAD
#undef S_IWRITE
#undef O_RDONLY
#undef O_WRONLY
#undef O_RDWR
#undef O_APPEND
#undef O_CREAT
#undef O_TRUNC
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_APPEND 8
#define O_CREAT 0x100
#define O_TRUNC 0x200
#define O_TEXT 0x4000
#define O_BINARY 0x8000
#define _S_IREAD 0x100
#define _S_IWRITE 0x80
#define S_IREAD 0x100
#define S_IWRITE 0x80
#ifdef __cplusplus
extern "C" {
#endif
char* itoa(int, char*, int); char* _itoa(int, char*, int); char* ltoa(long, char*, int); char* _ltoa(long, char*, int); char* strupr(char*); char* _strupr(char*); char* strlwr(char*); char* _strlwr(char*); int _chdrive(int); int _getdrive(void);
size_t _mbslen(const unsigned char*); unsigned char* _mbsinc(const unsigned char*); unsigned char* _mbsdec(const unsigned char*, const unsigned char*); unsigned char* _mbsninc(const unsigned char*, size_t); unsigned char* _mbsncpy(unsigned char*, const unsigned char*, size_t); int _ismbcspace(unsigned int); int _ismbblead(unsigned int); int _mbscmp(const unsigned char*, const unsigned char*);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
unsigned char* _mbschr(const unsigned char*, unsigned int);
inline char* _mbschr(const char* s, unsigned int c) { return (char*)_mbschr((const unsigned char*)s, c); }
inline char* _mbsninc(const char* s, size_t n) { return (char*)_mbsninc((const unsigned char*)s, n); }
inline char* _mbsinc(const char* s) { return (char*)_mbsinc((const unsigned char*)s); }
inline char* _mbsdec(const char* a, const char* b) { return (char*)_mbsdec((const unsigned char*)a, (const unsigned char*)b); }
inline size_t _mbslen(const char* s) { return _mbslen((const unsigned char*)s); }
inline char* _mbsncpy(char* d, const char* s, size_t n) { return (char*)_mbsncpy((unsigned char*)d, (const unsigned char*)s, n); }
inline int _mbscmp(const char* a, const char* b) { return _mbscmp((const unsigned char*)a, (const unsigned char*)b); }
#endif
#ifdef __cplusplus
extern "C" long game_time(long*);   // the game keeps times in 32 bits
inline long time(long* t) { return game_time(t); }
inline char* ctime(const long* t) { time_t v = *t; return ctime(&v); }
inline struct tm* localtime(const long* t) { time_t v = *t; return localtime(&v); }
unsigned char* _mbsstr(const unsigned char*, const unsigned char*); unsigned char* _mbsncat(unsigned char*, const unsigned char*, size_t); unsigned char* _mbsupr(unsigned char*); unsigned char* _mbscat(unsigned char*, const unsigned char*); unsigned char* _mbscpy(unsigned char*, const unsigned char*);
inline char* _mbsstr(const char* a, const char* b) { return (char*)_mbsstr((const unsigned char*)a, (const unsigned char*)b); }
inline char* _mbsncat(char* a, const char* b, size_t n) { return (char*)_mbsncat((unsigned char*)a, (const unsigned char*)b, n); }
#endif
#define open _open
#define close _close
#define read _read
#define write _write
#define lseek _lseek
#define tell _tell
#define eof _eof
#define unlink _unlink
#define access _access
#define mkdir _mkdir
#define fd_set ws_fd_set
#define select ws_select
#undef FD_SET
#define FD_SET ws_FD_SET
#include <io.h>
#ifdef __cplusplus
extern "C" { extern char* _pgmptr; void _splitpath(const char*, char*, char*, char*, char*); }
#endif
/* port_end */
#undef NULL
#define NULL 0
#define _iobuf _IO_FILE
#define DSBCAPS_CTRLDEFAULT 0xE0   /* pan, volume and frequency; dropped from newer headers */
#define NONAMELESSUNION_OFF 1
#define stricmp strcasecmp
#define _stricmp strcasecmp
#define strcmpi strcasecmp
#define _strcmpi strcasecmp
#define strnicmp strncasecmp
#define _strnicmp strncasecmp
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#include <strings.h>
#ifndef max
#define _USE_WINDEF_MINMAX
#endif
