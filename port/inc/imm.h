#pragma once
/* Input method editor (Asian text entry): the game keeps these handles as plain numbers. Not used on the console. */
#define HIMC unsigned long
#ifdef __cplusplus
extern "C" {
#endif
HIMC ImmGetContext(void*); HIMC ImmAssociateContext(void*, HIMC); int ImmSetOpenStatus(HIMC, int); int ImmNotifyIME(HIMC, unsigned long, unsigned long, unsigned long); int ImmReleaseContext(void*, HIMC);
#ifdef __cplusplus
}
#endif
