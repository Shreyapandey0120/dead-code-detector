#pragma once

#include "token.h"

typedef struct {
  TokenArray tokens;
  StringArray errors;
} LexerResult;

/* Tokenize a null-terminated C-string.
 * The returned LexerResult owns its memory; call lexer_result_free().
 */
LexerResult lexer_tokenize(const char* src);

void lexer_result_free(LexerResult* r);

