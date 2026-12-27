"""One-time edits to the game source so a modern compiler accepts it. Safe to run again."""
import re, glob
LIBC = 'malloc calloc free realloc memcpy memmove memset memcmp strlen strcpy strncpy strcat strcmp strncmp strstr strchr sprintf atoi atol atof open _open close _close read _read write _write lseek _lseek tell _tell eof _eof time ctime strnicmp _strnicmp stricmp _stricmp strcasecmp strncasecmp _ftol rand srand qsort abs exit unlink _unlink fopen fclose GetClientRect GetPaletteEntries SelectObject DeleteObject DeleteDC SendMessageA'.split()
MBS = '_mbsstr _mbsninc _ismbcspace _mbsncat _mbsinc _mbsdec _mbslen _mbsncpy _mbschr _mbscmp _mbsupr fprintf'.split()
n = 0
for f in glob.glob('src/*.cpp') + glob.glob('include/*.h'):
    b = open(f, 'rb').read().decode('latin1'); s = b
    # repeated declarations of library functions: the real headers are always included now
    s = re.sub(r'^[ \t]*extern "C" (?!int restore)[^;{}()]*?\b(' + '|'.join(LIBC) + r')\s*\([^;{}]*\);[ \t]*(//[^\n]*)?\r?\n', '', s, flags=re.M)
    if f.startswith('src'): s = re.sub(r'^(?:extern )?(?:const )?(?:void|int|char|long|unsigned int|unsigned long|size_t|unsigned char)[ \t*]*(?:__cdecl )?(?:' + '|'.join(LIBC + MBS) + r')\((?:[^;{}()]|\(\w*\))*\);[ \t]*\r?\n', '', s, flags=re.M)
    s = re.sub(r'operator new\s*\(\s*unsigned int\b', 'operator new(size_t', s); s = re.sub(r'operator new\[\]\s*\(\s*unsigned int\b', 'operator new[](size_t', s)
    if s != b: open(f, 'wb').write(s.encode('latin1')); n += 1
print(n, 'files edited')
