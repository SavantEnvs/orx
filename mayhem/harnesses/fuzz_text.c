/* orx text layout: orxText_SetSize + orxText_SetString on (possibly invalid) UTF-8 with a font
 * built through the orxFont API (see orxFuzz_CreateFont), reaching orxText_UpdateSize's fixed-size word wrap / overflow handling,
 * orxText_GetLineSize and orxFont_GetCharacterWidth (the code of upstream fixes 39a975c5 and
 * b02de114). Input: byte0 = width, byte1 = height (0 = auto), byte2 = flags, rest = text. */
#include "orx_fuzz_common.h"

static orxFONT *spstFont;

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  (void)argc; (void)argv;
  orxFuzz_EngineInit();
  spstFont = orxFuzz_CreateFont();
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  orxTEXT *pstText;
  char *zString;
  orxFLOAT fW, fH;
  if(size < 3 || size > 65536) return -1;
  pstText = orxText_Create();
  if(pstText == orxNULL) return 0;
  orxText_SetFont(pstText, spstFont);
  zString = orxFuzz_Dup(data + 3, size - 3);
  if(zString != NULL)
  {
    const orxSTRING zExtra = orxNULL;
    /* Glyphs are 1/1024..8/1024 wide and 1/64 high: byte0/1024 spans 0..~60 characters (x4 with
     * flag 1) and byte1/256 spans 0..~16 lines */
    orxFLOAT fWidth  = (orxFLOAT)data[0] / 1024.0f * ((data[2] & 1) ? 4.0f : 1.0f);
    orxFLOAT fHeight = (orxFLOAT)data[1] / 256.0f;
    if(data[2] & 2)
    {
      orxText_SetString(pstText, zString);
      orxText_SetSize(pstText, fWidth, fHeight, &zExtra);
    }
    else
    {
      orxText_SetSize(pstText, fWidth, fHeight, &zExtra);
      orxText_SetString(pstText, zString);
    }
    orxText_GetSize(pstText, &fW, &fH);
    orxU32 u32Lines = orxText_GetLineCount(pstText);
    for(orxU32 i = 0; i < u32Lines && i < 4096; i++)
    {
      orxText_GetLineSize(pstText, i, &fW, &fH);
    }
    (void)orxText_IsFixedSize(pstText);
    (void)orxText_GetString(pstText);
    if(data[2] & 4)
    {
      /* back to auto size, relayout */
      orxText_SetSize(pstText, orxFLOAT_0, orxFLOAT_0, orxNULL);
      orxText_GetSize(pstText, &fW, &fH);
    }
    free(zString);
  }
  orxText_Delete(pstText);
  return 0;
}
