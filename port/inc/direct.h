#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int _mkdir(const char*); int _chdir(const char*); char* _getcwd(char*, int); int _rmdir(const char*); int _getdrive(void);
#ifdef __cplusplus
}
#endif
