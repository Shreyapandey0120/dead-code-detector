#include "lexer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ensure_token_array_cap(TokenArray* a, size_t needed) {
  if (a->cap >= needed) return;
  size_t new_cap = a->cap ? a->cap : 16;
  while (new_cap < needed) new_cap *= 2;
  Token* new_data = (Token*)realloc(a->data, new_cap * sizeof(Token));
  if (!new_data) {
    fprintf(stderr, "Out of memory in token array resize.\n");
    exit(1);
  }
  a->data = new_data;
  a->cap = new_cap;
}

void token_array_init(TokenArray* a) {
  a->data = NULL;
  a->size = 0;
  a->cap = 0;
}

void token_array_push(TokenArray* a, Token t) {
  ensure_token_array_cap(a, a->size + 1);
  a->data[a->size++] = t;
}

void token_array_free(TokenArray* a) {
  if (!a) return;
  for (size_t i = 0; i < a->size; i++) {
    free(a->data[i].lexeme);
  }
  free(a->data);
  a->data = NULL;
  a->size = 0;
  a->cap = 0;
}

static void ensure_string_array_cap(StringArray* a, size_t needed) {
  if (a->cap >= needed) return;
  size_t new_cap = a->cap ? a->cap : 8;
  while (new_cap < needed) new_cap *= 2;
  char** new_data = (char**)realloc(a->data, new_cap * sizeof(char*));
  if (!new_data) {
    fprintf(stderr, "Out of memory in string array resize.\n");
    exit(1);
  }
  a->data = new_data;
  a->cap = new_cap;
}

void string_array_init(StringArray* a) {
  a->data = NULL;
  a->size = 0;
  a->cap = 0;
}

void string_array_push(StringArray* a, const char* s) {
  ensure_string_array_cap(a, a->size + 1);
  a->data[a->size] = (char*)malloc(strlen(s) + 1);
  if (!a->data[a->size]) {
    fprintf(stderr, "Out of memory in string allocation.\n");
    exit(1);
  }
  strcpy(a->data[a->size], s);
  a->size++;
}

void string_array_free(StringArray* a) {
  if (!a) return;
  for (size_t i = 0; i < a->size; i++) free(a->data[i]);
  free(a->data);
  a->data = NULL;
  a->size = 0;
  a->cap = 0;
}

const char* token_type_to_string(TokenType t) {
  switch (t) {
    case TOKEN_KEYWORD: return "KEYWORD";
    case TOKEN_IDENTIFIER: return "IDENTIFIER";
    case TOKEN_NUMBER: return "NUMBER";
    case TOKEN_OPERATOR: return "OPERATOR";
    case TOKEN_EOF: return "EOF";
    default: return "UNKNOWN";
  }
}

static int is_ident_start(int c) {
  return (isalpha(c) || c == '_');
}

static int is_ident_part(int c) {
  return (isalnum(c) || c == '_');
}

static int is_keyword(const char* s) {
  return (strcmp(s, "int") == 0) || (strcmp(s, "return") == 0);
}

static Token make_token(TokenType type, const char* lexeme, int line, int col) {
  Token t;
  t.type = type;
  t.lexeme = (char*)malloc(strlen(lexeme) + 1);
  if (!t.lexeme) {
    fprintf(stderr, "Out of memory in token lexeme.\n");
    exit(1);
  }
  strcpy(t.lexeme, lexeme);
  t.line = line;
  t.col = col;
  return t;
}

static void add_error(LexerResult* r, int line, int col, const char* msg) {
  char buf[512];
  snprintf(buf, sizeof(buf), "Lexical error at %d:%d: %s", line, col, msg);
  string_array_push(&r->errors, buf);
}

LexerResult lexer_tokenize(const char* src) {
  LexerResult r;
  token_array_init(&r.tokens);
  string_array_init(&r.errors);

  if (!src) {
    add_error(&r, 1, 1, "Input source is null.");
    return r;
  }

  int i = 0;
  int line = 1;
  int col = 1;

  while (src[i] != '\0') {
    char c = src[i];

    /* whitespace */
    if (c == ' ' || c == '\t' || c == '\r') {
      i++;
      col++;
      continue;
    }
    if (c == '\n') {
      i++;
      line++;
      col = 1;
      continue;
    }

    /* identifiers/keywords */
    if (is_ident_start((unsigned char)c)) {
      int start = i;
      int start_col = col;
      i++;
      col++;
      while (src[i] != '\0' && is_ident_part((unsigned char)src[i])) {
        i++;
        col++;
      }
      int len = i - start;
      char* tmp = (char*)malloc((size_t)len + 1);
      if (!tmp) {
        fprintf(stderr, "Out of memory in identifier lexeme.\n");
        exit(1);
      }
      memcpy(tmp, &src[start], (size_t)len);
      tmp[len] = '\0';

      TokenType tt = is_keyword(tmp) ? TOKEN_KEYWORD : TOKEN_IDENTIFIER;
      token_array_push(&r.tokens, make_token(tt, tmp, line, start_col));
      free(tmp);
      continue;
    }

    /* numbers */
    if (isdigit((unsigned char)c)) {
      int start = i;
      int start_col = col;
      i++;
      col++;
      while (src[i] != '\0' && isdigit((unsigned char)src[i])) {
        i++;
        col++;
      }
      int len = i - start;
      char* tmp = (char*)malloc((size_t)len + 1);
      if (!tmp) {
        fprintf(stderr, "Out of memory in number lexeme.\n");
        exit(1);
      }
      memcpy(tmp, &src[start], (size_t)len);
      tmp[len] = '\0';

      token_array_push(&r.tokens, make_token(TOKEN_NUMBER, tmp, line, start_col));
      free(tmp);
      continue;
    }

    /* operators / punctuation (minimal subset) */
    if (c == '=' || c == '+' || c == '-' || c == '*' || c == '/' ||
        c == ';' || c == '(' || c == ')' || c == '{' || c == '}') {
      char lex[2] = {c, '\0'};
      token_array_push(&r.tokens, make_token(TOKEN_OPERATOR, lex, line, col));
      i++;
      col++;
      continue;
    }

    /* unsupported character */
    {
      char msg[64];
      snprintf(msg, sizeof(msg), "Unsupported character '%c'", c);
      add_error(&r, line, col, msg);
      i++;
      col++;
    }
  }

  /* optional explicit EOF token for easier parsing */
  token_array_push(&r.tokens, make_token(TOKEN_EOF, "<eof>", line, col));

  return r;
}

void lexer_result_free(LexerResult* r) {
  if (!r) return;
  token_array_free(&r->tokens);
  string_array_free(&r->errors);
}

