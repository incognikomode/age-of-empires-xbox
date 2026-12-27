#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct _finddata_t { unsigned attrib; long time_create, time_access, time_write; unsigned long size; char name[260]; };
long _findfirst(const char*, struct _finddata_t*); int _findnext(long, struct _finddata_t*); int _findclose(long);
int _open(const char*, int, ...); int _close(int); int _read(int, void*, unsigned int); int _write(int, const void*, unsigned int); long _lseek(int, long, int); long _tell(int); int _eof(int); long _filelength(int); int _access(const char*, int); int _unlink(const char*); int _chmod(const char*, int); int _chsize(int, long);
#ifdef __cplusplus
}
#endif
#define _A_NORMAL 0
#define _A_RDONLY 1
#define _A_HIDDEN 2
#define _A_SYSTEM 4
#define _A_SUBDIR 16
#define _A_ARCH 32
