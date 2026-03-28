#pragma once

#include "token.h"
#include "ast.h"

typedef struct {
  /* For now, the parser will only output errors and leave TAC generation to tac.c later. */
  StringArray errors;
  Program* program; /* may be NULL if parse failed badly */
} ParserResult;

ParserResult parser_parse(TokenArray* tokens);
void parser_result_free(ParserResult* r);

