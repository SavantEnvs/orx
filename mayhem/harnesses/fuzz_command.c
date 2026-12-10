/* orx command interpreter: each input line goes to orxCommand_Evaluate (tokenizer, trie lookup,
 * stack push/pop `>`/`<`, numeric/vector/string argument parsing) and the result is printed back
 * with orxCommand_PrintVar. Only allow-listed Command.* / Config.* commands are registered. */
#include "orx_fuzz_common.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
  (void)argc; (void)argv;
  orxFuzz_EngineInit();
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  char *zBuffer, *zLine, *zNext;
  char acOut[1024];
  if(size > 65536) return -1;
  zBuffer = orxFuzz_Dup(data, size);
  if(zBuffer == NULL) return 0;
  for(zLine = zBuffer; zLine != NULL; zLine = zNext)
  {
    orxCOMMAND_VAR stResult;
    zNext = strchr(zLine, '\n');
    if(zNext != NULL) *zNext++ = '\0';
    memset(&stResult, 0, sizeof(stResult));
    if(orxCommand_Evaluate(zLine, &stResult) != orxNULL)
    {
      orxCommand_PrintVar(acOut, sizeof(acOut), &stResult);
    }
  }
  orxConfig_Clear(orxNULL);
  free(zBuffer);
  return 0;
}
