/* orx string parsing API: the numeric/vector/bool parsers (orxString_To*), base extraction,
 * the UTF-8 decoder/encoder (GetFirstCharacterCodePoint, PrintUTF8Character, GetCharacterCount),
 * search and the string-ID store round trip. */
#include "orx_fuzz_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  (void)argc; (void)argv;
  orxFuzz_EngineInit();
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char *z;
  const orxSTRING zRemaining;
  orxS32 s32; orxU32 u32; orxS64 s64; orxU64 u64; orxFLOAT f; orxVECTOR v; orxBOOL b;
  char acOut[16];
  if(size > 65536) return -1;
  z = orxFuzz_Dup(data, size);
  if(z == NULL) return 0;

  /* Each parser consumes from where the previous one stopped */
  zRemaining = z;
  (void)orxString_ExtractBase(zRemaining, &zRemaining);
  orxString_ToS32(z, &s32, &zRemaining);
  orxString_ToU32(zRemaining, &u32, &zRemaining);
  orxString_ToS64(zRemaining, &s64, &zRemaining);
  orxString_ToU64(zRemaining, &u64, &zRemaining);
  orxString_ToFloat(zRemaining, &f, &zRemaining);
  orxString_ToVector(zRemaining, &v, &zRemaining);
  orxString_ToBool(zRemaining, &b, &zRemaining);
  orxString_ToVector(z, &v, orxNULL);
  orxString_ToFloat(z, &f, orxNULL);

  /* UTF-8 walk, re-encoding every code point */
  for(const orxCHAR *pc = z; *pc != orxCHAR_NULL;)
  {
    orxU32 u32CP = orxString_GetFirstCharacterCodePoint(pc, &pc);
    if(u32CP == orxU32_UNDEFINED) break;
    orxString_PrintUTF8Character(acOut, sizeof(acOut), u32CP);
  }
  (void)orxString_GetCharacterCount(z);
  (void)orxString_SearchString(z, "@");
  (void)orxString_GetExtension(z);

  /* String hashing (orxString_GetID would intern the input for the process lifetime, so the
   * store is not fed fuzzed strings) */
  (void)orxString_Hash(z);
  free(z);
  return 0;
}
