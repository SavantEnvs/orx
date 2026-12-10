/* Shared setup for the orx fuzz harnesses.
 *
 * The engine is initialised ONCE per process (headless build: dummy display/sound/input, Home
 * render plugin). The executable is named orxfuzz for the engine, so it looks for orxfuzz.ini in
 * the working directory (none exists in Mayhem's scratch cwd). No allowed command writes files;
 * `@file@` includes in fuzzed config are read relative to the working directory.
 *
 * Kept across inputs on purpose:
 *  - the engine modules themselves (re-initialising per input would cost a full engine boot);
 *  - the command registry, reduced at init to an ALLOW-LIST: Command.* and Config.* commands that
 *    neither touch files, plugins, the clipboard, the process (Exit) nor keep state outside the
 *    config store (aliases), and nothing random. Config `%` lines go through the same registry.
 * Reset per input: the whole config store (orxConfig_Clear), which is where every allowed command
 * keeps its state, plus whatever objects/texts the harness created (deleted before returning).
 */
#ifndef ORX_FUZZ_COMMON_H
#define ORX_FUZZ_COMMON_H

#include "orx.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static orxSTATUS orxFASTCALL orxFuzz_Init() { return orxSTATUS_SUCCESS; }
static void orxFASTCALL orxFuzz_Exit() {}

static const char *const sazOrxFuzzDenied[] = {
  "Command.Exit", "Command.Repeat", "Command.LoadPlugin", "Command.UnloadPlugin",
  "Command.GetClipboard", "Command.SetClipboard", "Command.GetApplicationSaveDirectory",
  "Command.GetHomeDirectory", "Command.AddAlias", "Command.RemoveAlias", "Command.Random",
  "Command.Help", "Command.ListCommands", "Command.ListAliases", "Command.LogAllStructures",
  "Config.Load", "Config.Reload", "Config.Save", "Config.GetSystem",
  NULL
};

static int orxFuzz_IsAllowed(const char *zName)
{
  if((strncmp(zName, "Command.", 8) != 0) && (strncmp(zName, "Config.", 7) != 0))
  {
    return 0;
  }
  for(int i = 0; sazOrxFuzzDenied[i] != NULL; i++)
  {
    if(strcmp(zName, sazOrxFuzzDenied[i]) == 0)
    {
      return 0;
    }
  }
  return 1;
}

static void orxFuzz_RestrictCommands()
{
  /* Collects every registered command first, then unregisters the ones not allowed */
  static char azNames[1024][128];
  int n = 0;
  const orxSTRING zCmd;
  for(zCmd = orxCommand_GetNext(orxNULL, orxNULL, orxNULL);
      (zCmd != orxNULL) && (n < 1024);
      zCmd = orxCommand_GetNext(orxNULL, zCmd, orxNULL))
  {
    strncpy(azNames[n], zCmd, sizeof(azNames[n]) - 1);
    azNames[n][sizeof(azNames[n]) - 1] = '\0';
    n++;
  }
  for(int i = 0; i < n; i++)
  {
    /* Aliases (Math.Add, Save, Exit, ...) are left alone: unregistering one would remove the
     * command it points to, and an alias to a removed command simply fails to evaluate */
    if(orxCommand_IsAlias(azNames[i])) continue;
    if(!orxFuzz_IsAllowed(azNames[i]))
    {
      orxCommand_Unregister(azNames[i]);
    }
  }
}

static void orxFuzz_EngineInit()
{
  static char *azArgs[] = {(char *)"orxfuzz", NULL};
  orxDEBUG_INIT();
  orxModule_Register(orxMODULE_ID_MAIN, "MAIN", orx_MainSetup, orxFuzz_Init, orxFuzz_Exit);
  if((orxParam_SetArgs(1, azArgs) == orxSTATUS_FAILURE)
  || (orxModule_Init(orxMODULE_ID_MAIN) == orxSTATUS_FAILURE))
  {
    abort();
  }
  orxFuzz_RestrictCommands();
  orxConfig_Clear(orxNULL);
}

/* A font built through the public orxFont API. The headless dummy display reports every bitmap
 * as 1x1, so the shipped default font (sized from its real texture) maps no glyph width; this one
 * packs its glyphs into that 1x1 texture with fractional widths so text layout has real,
 * per-character widths to work with (ASCII, Latin-1 and a few multi-byte code points). */
static orxFONT *orxFuzz_CreateFont()
{
  static const char szList[] =
    " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~"
    "\xc3\xa0\xc3\xa9\xc3\xbc\xc3\x9f\xe2\x82\xac\xe2\x80\xa6\xe3\x81\x82\xf0\x9f\x98\x80";
  static orxFLOAT afWidths[128];
  orxFONT *pstFont = orxFont_Create();
  orxFONT *pstDefault = orxFont_Get(orxFONT_KZ_DEFAULT_FONT_NAME);
  orxVECTOR vSize;
  orxU32 u32Count = orxString_GetCharacterCount(szList);
  if((pstFont == orxNULL) || (pstDefault == orxNULL) || (u32Count > 128)) abort();
  for(orxU32 i = 0; i < u32Count; i++)
  {
    /* 1/1024 .. 8/1024: the whole list fits on one 1-unit-wide atlas row */
    afWidths[i] = (orxFLOAT)((i % 8) + 1) / 1024.0f;
  }
  if((orxFont_SetTexture(pstFont, orxFont_GetTexture(pstDefault)) == orxSTATUS_FAILURE)
  || (orxFont_SetCharacterList(pstFont, szList) == orxSTATUS_FAILURE)
  || (orxFont_SetCharacterHeight(pstFont, 1.0f / 64.0f) == orxSTATUS_FAILURE)
  || (orxFont_SetCharacterWidthList(pstFont, u32Count, afWidths) == orxSTATUS_FAILURE)
  || (orxFont_SetSize(pstFont, orxVector_Set(&vSize, orxFLOAT_1, orxFLOAT_1, orxFLOAT_0)) == orxSTATUS_FAILURE))
  {
    abort();
  }
  return pstFont;
}

/* Copies the input to a mutable NUL-terminated buffer (orxConfig_LoadFromMemory and the
 * orxSTRING API both take NUL-terminated text) */
static char *orxFuzz_Dup(const uint8_t *data, size_t size)
{
  char *z = (char *)malloc(size + 1);
  if(z != NULL)
  {
    memcpy(z, data, size);
    z[size] = '\0';
  }
  return z;
}

/* Reads back every key of every section through the typed getters */
static void orxFuzz_ReadAllConfig(orxU32 u32MaxSections)
{
  orxU32 u32Sections = orxConfig_GetSectionCount();
  if(u32Sections > u32MaxSections) u32Sections = u32MaxSections;
  for(orxU32 i = 0; i < u32Sections; i++)
  {
    const orxSTRING zSection = orxConfig_GetSection(i);
    if((zSection == orxNULL) || (orxConfig_PushSection(zSection) == orxSTATUS_FAILURE)) continue;
    orxU32 u32Keys = orxConfig_GetKeyCount();
    if(u32Keys > 64) u32Keys = 64;
    for(orxU32 k = 0; k < u32Keys; k++)
    {
      const orxSTRING zKey = orxConfig_GetKey(k);
      orxVECTOR v;
      if(zKey == orxNULL) continue;
      (void)orxConfig_GetString(zKey);
      (void)orxConfig_GetFloat(zKey);
      (void)orxConfig_GetS64(zKey);
      (void)orxConfig_GetU32(zKey);
      (void)orxConfig_GetBool(zKey);
      (void)orxConfig_GetVector(zKey, &v);
      (void)orxConfig_GetColorVector(zKey, orxCOLORSPACE_COMPONENT, &v);
      (void)orxConfig_IsInheritedValue(zKey);
      (void)orxConfig_IsRandomValue(zKey);
      (void)orxConfig_GetValueSource(zKey);
      if(orxConfig_IsList(zKey))
      {
        orxS32 s32Count = orxConfig_GetListCount(zKey);
        if(s32Count > 16) s32Count = 16;
        for(orxS32 l = 0; l < s32Count; l++)
        {
          (void)orxConfig_GetListString(zKey, l);
          (void)orxConfig_GetListFloat(zKey, l);
          (void)orxConfig_GetListVector(zKey, l, &v);
        }
      }
    }
    (void)orxConfig_GetParent(zSection);
    orxConfig_PopSection();
  }
}

#endif
