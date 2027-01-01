// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ast_cartridge.c
//      Purpose :   The Astrocade's cartridges.
//      Date :      31st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Files are copies of the ROM, which is at $2000. The first byte is $55 if it adds games to the ROM's menu, or $C3, a jump, if it runs at once.
//      They are 2K, 4K or 8K.
//
//      Two kinds that people have made since have many programs in one, of 256K or 512K. They are 4K banks : the last is at $2000, and the one at
//      $3000 is chosen by reading from the last 64 or 128 addresses before $4000.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "ast_module.h"

#define SHORTEST        (256)
#define BANK            (0x1000)
#define END             (CART_ADDRESS + CART_PLAIN)
#define ADDS_GAMES      (0x55)
#define RUNS            (0xC3)

static char where[FS_MAXFILENAMESIZE+1] = "",title[CART_TITLE] = "";
static uint8_t *contents = NULL;
static int length = 0,bank = 0;

const char *CARWhere(void) { return where; }
const char *CARTitle(void) { return title; }
bool CARIsIn(void) { return contents != NULL; }
bool CARIsBASIC(void) { return strstr(title,"BASIC") != NULL || strstr(title,"Basic") != NULL; }

static int _Banks(void) { return (length > CART_PLAIN) ? length / BANK : 0; }

uint8_t *CARPage(int half) {
    if (contents == NULL) return NULL;
    if (_Banks() == 0) return contents + half * BANK;
    return contents + ((half == 0) ? _Banks() - 1 : bank) * BANK;
}

int CARSwitches(void) { return (_Banks() == 0) ? 0x10000 : END - _Banks(); }

uint8_t CARSetBank(uint16_t address) { bank = address & (_Banks() - 1);return bank; }

void CARReset(void) { bank = 0; }

const char *CARCheck(uint8_t first,int32_t size) {
    if (size < SHORTEST) return "the file is too short";
    if (size == CART_MOST || size == CART_MOST / 2) return NULL;                    // (What they start with is in the last bank.)
    if (size > CART_PLAIN) return "it isn't a size that they are";
    return (first != ADDS_GAMES && first != RUNS) ? "not a cartridge" : NULL;
}

static void _Remove(void) {
    free(contents);contents = NULL;length = 0;
    where[0] = title[0] = '\0';
}

const char *CARInsertData(const char *name,const uint8_t *data,int32_t size) {
    char newWhere[sizeof(where)];
    const char *problem = CARCheck(data[0],size);
    if (problem != NULL) return problem;
    const int32_t room = (size < CART_PLAIN) ? CART_PLAIN : size;                   // (There is nothing after a short one.)
    uint8_t *copy = malloc(room);
    if (copy == NULL) return "there is no memory for it";
    memset(copy,0xFF,room);memcpy(copy,data,size);
    snprintf(newWhere,sizeof(newWhere),"%s",name);                                  // (name may be where)
    _Remove();
    contents = copy;length = size;
    strcpy(where,newWhere);
    const char *last = strrchr(where,'/');
    snprintf(title,sizeof(title),"%.32s",(last == NULL) ? where : last + 1);
    char *type = strrchr(title,'.');
    if (type != NULL && type != title) *type = '\0';
    return NULL;
}

const char *CARInsert(const char *name) {
    if (name[0] == '\0') { _Remove();return NULL; }
    const int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return "can't open the file";
    const int32_t size = FSSize(h);
    const char *problem = (size < SHORTEST) ? "the file is too short" : (size > CART_MOST) ? "the file is too long" : NULL;
    uint8_t *data = (problem == NULL) ? malloc(size) : NULL;
    if (problem == NULL && data == NULL) problem = "there is no memory for it";
    if (problem == NULL && FSRead(h,data,size) != size) problem = "it can't be read";
    FSClose(h);
    if (problem == NULL) problem = CARInsertData(name,data,size);
    free(data);
    return problem;
}
