#pragma once

#include "token.h"
#include "ast.h"

typedef struct {
  StringArray tac_lines; /* each entry is a TAC statement string */
  StringArray errors;    /* parsing/codegen errors */
} TacResult;

TacResult tac_generate(Program* program);
void tac_result_free(TacResult* r);

