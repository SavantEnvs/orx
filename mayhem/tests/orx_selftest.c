/* Known-answer self-test for the orx code the fuzz targets exercise (config parser, command
 * interpreter, string parsers / UTF-8 decoder, text layout). Prints one `PASS <name>` /
 * `FAIL <name>` line per check; mayhem/test.sh counts them against the expected total. */
#include "orx_fuzz_common.h"
#include <stdio.h>
#include <math.h>

static int siFailed = 0;
#define CHECK(NAME, COND) do { int ok_ = (COND) ? 1 : 0; printf("%s %s\n", ok_ ? "PASS" : "FAIL", NAME); if(!ok_) siFailed++; } while(0)

static const char *Eval(const char *zLine, char *acOut, size_t uSize)
{
  orxCOMMAND_VAR stResult;
  char acLine[256];
  memset(&stResult, 0, sizeof(stResult));
  snprintf(acLine, sizeof(acLine), "%s", zLine);
  acOut[0] = '\0';
  if(orxCommand_Evaluate(acLine, &stResult) == orxNULL) return "<null>";
  orxCommand_PrintVar(acOut, (orxU32)uSize, &stResult);
  return acOut;
}

int main(void)
{
  char acOut[256];
  orxFuzz_EngineInit();

  /* Config parser */
  {
    char acCfg[] =
      "[Base]\nA = 3\nB = 1.5\nL = alpha # beta # gamma\nV = (1, 2, 3)\nS = \"quoted ; not a comment\"\n"
      "[Child@Base]\nC = %Command.Add 2 3\nD = @Base.B\n";
    orxVECTOR v;
    CHECK("config_load", orxConfig_LoadFromMemory(acCfg, (orxU32)strlen(acCfg)) != orxSTATUS_FAILURE);
    orxConfig_PushSection("Base");
    CHECK("config_s32", orxConfig_GetS32("A") == 3);
    CHECK("config_float", fabsf(orxConfig_GetFloat("B") - 1.5f) < 1e-6f);
    CHECK("config_list_count", orxConfig_GetListCount("L") == 3);
    CHECK("config_list_item", strcmp(orxConfig_GetListString("L", 1), "beta") == 0);
    CHECK("config_vector", orxConfig_GetVector("V", &v) != orxNULL && v.fX == 1.0f && v.fY == 2.0f && v.fZ == 3.0f);
    CHECK("config_quoted", strcmp(orxConfig_GetString("S"), "quoted ; not a comment") == 0);
    orxConfig_PopSection();
    orxConfig_PushSection("Child");
    CHECK("config_inherit", orxConfig_GetS32("A") == 3);
    CHECK("config_value_ref", fabsf(orxConfig_GetFloat("D") - 1.5f) < 1e-6f);
    CHECK("config_command_value", orxConfig_GetS32("C") == 5);
    orxConfig_PopSection();
    orxConfig_Clear(orxNULL);
    CHECK("config_clear", orxConfig_HasSection("Base") == orxFALSE);
  }

  /* Command interpreter */
  CHECK("command_add", strcmp(Eval("Command.Add 2 3", acOut, sizeof(acOut)), "5") == 0);
  CHECK("command_multiply_vector", strcmp(Eval("Command.Multiply (1, 2, 3) 2", acOut, sizeof(acOut)), "(2, 4, 6)") == 0);
  CHECK("command_upper", strcmp(Eval("Command.GetUpperCaseString abc", acOut, sizeof(acOut)), "ABC") == 0);
  CHECK("command_strlen", strcmp(Eval("Command.GetStringLength hello", acOut, sizeof(acOut)), "5") == 0);
  CHECK("command_unknown", strcmp(Eval("Command.NoSuchCommand 1", acOut, sizeof(acOut)), "<null>") == 0);
  CHECK("command_denied_exit", orxCommand_IsRegistered("Command.Exit") == orxFALSE);

  /* String parsers / UTF-8 */
  {
    orxS32 s32 = 0; orxFLOAT f = 0; orxVECTOR v; orxBOOL b = orxFALSE; const orxSTRING zRem = orxNULL;
    CHECK("string_hex", orxString_ToS32("0x1F", &s32, orxNULL) != orxSTATUS_FAILURE && s32 == 31);
    CHECK("string_remaining", orxString_ToS32("42abc", &s32, &zRem) != orxSTATUS_FAILURE && s32 == 42 && strcmp(zRem, "abc") == 0);
    CHECK("string_float", orxString_ToFloat("2.25", &f, orxNULL) != orxSTATUS_FAILURE && f == 2.25f);
    CHECK("string_vector", orxString_ToVector("(4, 5, 6)", &v, orxNULL) != orxSTATUS_FAILURE && v.fX == 4.0f && v.fZ == 6.0f);
    CHECK("string_bool", orxString_ToBool("true", &b, orxNULL) != orxSTATUS_FAILURE && b == orxTRUE);
    CHECK("string_utf8_count", orxString_GetCharacterCount("h\xc3\xa9llo\xe2\x82\xac") == 6);
    CHECK("string_utf8_codepoint", orxString_GetFirstCharacterCodePoint("\xe2\x82\xac", orxNULL) == 0x20AC);
    CHECK("string_utf8_invalid", orxString_GetFirstCharacterCodePoint("\xc3", orxNULL) == orxU32_UNDEFINED);
  }

  /* Text layout with the default font */
  {
    orxTEXT *pstText = orxText_Create();
    orxFONT *pstFont = orxFuzz_CreateFont();
    orxFLOAT fW = 0, fH = 0, fW1 = 0, fH1 = 0;
    CHECK("text_create", pstText != orxNULL && pstFont != orxNULL);
    if(pstText != orxNULL && pstFont != orxNULL)
    {
      orxText_SetFont(pstText, pstFont);
      orxText_SetString(pstText, "hello\nworld!");
      orxText_GetSize(pstText, &fW, &fH);
      orxText_GetLineSize(pstText, 0, &fW1, &fH1);
      CHECK("text_line_count", orxText_GetLineCount(pstText) == 2);
      CHECK("text_auto_size", fW > fW1 && fW1 > 0 && fH == 2 * fH1);
      orxText_SetString(pstText, "one two three four five six");
      orxText_SetSize(pstText, fW1, orxFLOAT_0, orxNULL);
      CHECK("text_wrap", orxText_IsFixedSize(pstText) && orxText_GetLineCount(pstText) == 6);
      orxText_Delete(pstText);
    }
  }

  printf("SELFTEST failed=%d\n", siFailed);
  fflush(stdout);
  _exit(siFailed == 0 ? 0 : 1);
}
