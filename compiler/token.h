#pragma once

#include <stddef.h>

typedef enum {
  TOKEN_KEYWORD = 0,
  TOKEN_IDENTIFIER = 1,
  TOKEN_NUMBER = 2,
  TOKEN_OPERATOR = 3,
  TOKEN_EOF = 4
} TokenType;

typedef struct {
  TokenType type;
  char* lexeme; /* heap-owned */
  int line;
  int col;
} Token;

typedef struct {
  Token* data;   /* heap-owned */
  size_t size;   /* number of tokens */
  size_t cap;    /* capacity */
} TokenArray;

typedef struct {
  char** data; /* heap-owned strings */
  size_t size;
  size_t cap;
} StringArray;

void token_array_init(TokenArray* a);
void token_array_push(TokenArray* a, Token t);
void token_array_free(TokenArray* a);

void string_array_init(StringArray* a);
void string_array_push(StringArray* a, const char* s);
void string_array_free(StringArray* a);

const char* token_type_to_string(TokenType t);

