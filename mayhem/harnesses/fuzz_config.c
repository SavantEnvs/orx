/* orx config parser: orxConfig_LoadFromMemory on the input (sections, inheritance, lists,
 * random values, blocks, `%` command lines through the allow-listed command registry, `@file@`
 * includes resolved in the scratch cwd), then every value read back through the typed getters. */
#include "orx_fuzz_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  (void)argc; (void)argv;
  orxFuzz_EngineInit();
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char *zBuffer;
  if(size > 0xFFFFFFF0u) return -1;
  zBuffer = orxFuzz_Dup(data, size);
  if(zBuffer == NULL) return 0;
  orxConfig_LoadFromMemory(zBuffer, (orxU32)size);
  orxFuzz_ReadAllConfig(256);
  orxConfig_Clear(orxNULL);
  free(zBuffer);
  return 0;
}
