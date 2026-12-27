// The assembly routines: three rectangle copies rewritten in C++, and entry points for the converted sprite engine and decompressor.
#include <windows.h>
#include "../../include/drawarea.h"
#include "../../include/asm_draw.h"
void TDrawArea::PtrClear(tagRECT* r, int color) {
    int l = 0, t = 0, rt = Width, b = Height; if (r) l = r->left, t = r->top, rt = r->right, b = r->bottom;
    if (rt < 0 || l > rt || l >= Width || b < 0 || t > b || t >= Height) return;
    if (l < 0) l = 0; if (rt >= Width) rt = Width - 1; if (t < 0) t = 0; if (b >= Height) b = Height - 1;
    int own = DrawSystem && DrawSystem->DrawType == 2; if (own && !Lock((char*)"PtrClear", 1)) return;
    for (int y = t; y <= b; y++) memset((unsigned char*)CurDisplayOffsets[y] + l, color, rt - l + 1);
    if (own) Unlock((char*)"PtrClear");
}
void TDrawArea::PtrSpanCopy(TDrawArea* d, long dx, long dy, tagRECT* r, unsigned char** spans) {   // copies only the pixels listed as spans
    if (r->left < 0 || r->left > r->right || r->right >= Width || r->top < 0 || r->top > r->bottom || r->bottom >= Height) return;
    int n = r->bottom - r->top + 1; if (dx < 0 || dx >= d->Width || dy < 0 || dy >= d->Height) return; if (n + dy > d->Height) n = d->Height - dy;
    if (DrawSystem && DrawSystem->DrawType == 2 && !d->Lock((char*)"PtrSpanCopy", 1)) return;
    for (int y = 0; y < n; y++) { unsigned char* s = (unsigned char*)CurDisplayOffsets[r->top + y] + r->left; unsigned char* o = (unsigned char*)d->CurDisplayOffsets[dy + y] + dx;
        for (int* k = (int*)spans[r->top + y]; k; k = (int*)k[0]) if (k[3] >= k[2]) memcpy(o + k[2], s + k[2], k[3] - k[2] + 1); }
}
void TDrawArea::OverlayMemCopy(tagRECT& s, tagRECT& d, int dx, int dy, int ox, int oy) {   // scrolls the map picture
    if (!dx && !dy) return; int own = DrawSystem && DrawSystem->DrawType == 2; if (own && !Lock((char*)"OverlayMemCopy", 1)) return;
    int n = s.bottom - s.top + 1, w = (s.right - s.left + 4 >> 2) * 4, step = dy < 0 ? -1 : 1, a = (dy < 0 ? s.bottom : s.top) + oy, b = (dy < 0 ? d.bottom : d.top) + oy;
    int back = dy == 0 && dx < 0, sx = (back ? s.right + 1 - w : s.left) + ox, tx = (back ? d.right + 1 - w : d.left) + ox;
    for (; n-- > 0; a += step, b += step) memmove((unsigned char*)CurDisplayOffsets[b] + tx, (unsigned char*)CurDisplayOffsets[a] + sx, w);
    if (own) Unlock((char*)"OverlayMemCopy");
}
extern "C" {
typedef unsigned U; U draw_run(U, const U*, int); U inf_run(U, const U*, int);
#define FN(x) extern const U x;
FN(draw_at_ASMSet_Shadowing) FN(draw_at_ASMSet_Surface_Info) FN(draw_at_ASMSet_Color_Xform) FN(draw_at_ASMGet_Color_Xform) FN(draw_at_ASMSet_Xlate_Table) FN(draw_at_ASMDraw_HLine) FN(draw_at_ASMDraw_Sprite) FN(inf_at_Inf32BufSize) FN(inf_at_Inf32Decode)
void ASMSet_Shadowing(unsigned long a, unsigned long b, unsigned long c, unsigned long d) { U v[] = {(U)a, (U)b, (U)c, (U)d}; draw_run(draw_at_ASMSet_Shadowing, v, 4); }
void ASMSet_Surface_Info(void* a, void* b, void* c, long d, long e, long f, long g) { U v[] = {(U)a, (U)b, (U)c, (U)d, (U)e, (U)f, (U)g}; draw_run(draw_at_ASMSet_Surface_Info, v, 7); }
void ASMSet_Color_Xform(int c) { U v[] = {(U)c}; draw_run(draw_at_ASMSet_Color_Xform, v, 1); } int ASMGet_Color_Xform(void) { return draw_run(draw_at_ASMGet_Color_Xform, 0, 0); } void ASMSet_Xlate_Table(void* t) { U v[] = {(U)t}; draw_run(draw_at_ASMSet_Xlate_Table, v, 1); }
void ASMDraw_HLine(long a, long b, long c, unsigned long d) { U v[] = {(U)a, (U)b, (U)c, (U)d}; draw_run(draw_at_ASMDraw_HLine, v, 4); }
void ASMDraw_Sprite(void* a, long b, long c, long d, long e, long f, long g, int h) { U v[] = {(U)a, (U)b, (U)c, (U)d, (U)e, (U)f, (U)g, (U)h}; draw_run(draw_at_ASMDraw_Sprite, v, 8); }
int Inf32BufSize() { return inf_run(inf_at_Inf32BufSize, 0, 0); }
int Inf32Decode(void* a, int b, void* c, void* d, int e, void* f, void* g, int h) { U v[] = {(U)a, (U)b, (U)c, (U)d, (U)e, (U)f, (U)g, (U)h}; return inf_run(inf_at_Inf32Decode, v, 8); }
}
