/* orx objects from config: load the input as config, then orxObject_CreateFromConfig for the
 * first sections (graphics, texts, anims, FX, spawners, timelines, triggers, bodies/physics,
 * sounds on the dummy sound system, children), then delete every object created. */
#include "orx_fuzz_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  (void)argc; (void)argv;
  orxFuzz_EngineInit();
  return 0;
}

static void DeleteAllObjects()
{
  orxSTRUCTURE *pstStructure = orxStructure_GetFirst(orxSTRUCTURE_ID_OBJECT);
  while(pstStructure != orxNULL)
  {
    /* Deleting an object may delete its owned children too: restart from the first one */
    if(orxObject_Delete(orxOBJECT(pstStructure)) != orxSTATUS_FAILURE)
    {
      pstStructure = orxStructure_GetFirst(orxSTRUCTURE_ID_OBJECT);
    }
    else
    {
      pstStructure = orxStructure_GetNext(pstStructure);
    }
  }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char *zBuffer;
  if(size > 65536) return -1;
  zBuffer = orxFuzz_Dup(data, size);
  if(zBuffer == NULL) return 0;
  if(orxConfig_LoadFromMemory(zBuffer, (orxU32)size) != orxSTATUS_FAILURE)
  {
    orxU32 u32Sections = orxConfig_GetSectionCount();
    if(u32Sections > 32) u32Sections = 32;
    for(orxU32 i = 0; i < u32Sections; i++)
    {
      const orxSTRING zSection = orxConfig_GetSection(i);
      if(zSection != orxNULL)
      {
        /* sections may be renamed/cleared by commands run during creation: copy the name */
        char acName[256];
        strncpy(acName, zSection, sizeof(acName) - 1);
        acName[sizeof(acName) - 1] = '\0';
        (void)orxObject_CreateFromConfig(acName);
      }
    }
  }
  DeleteAllObjects();
  orxConfig_Clear(orxNULL);
  free(zBuffer);
  return 0;
}
