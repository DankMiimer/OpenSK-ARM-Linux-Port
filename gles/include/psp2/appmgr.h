#ifndef KES_PSP2_APPMGR_H
#define KES_PSP2_APPMGR_H
#include <psp2/types.h>
int sceAppMgrGetDevInfo(const char *dev, uint64_t *size, uint64_t *left); /* of the card the game's data is on */
#endif
