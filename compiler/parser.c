#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  TokenArray* tokens;
  size_t pos;
  StringArray errors;
} Parser;

static Token* cur(Parser* p) {
  if (!p || !p->tokens || p->pos >= p->tokens->size) return NULL;
  return &p->tokens->data[p->pos];
}

static void advance(Parser* p) {
  if (!p || !p->tokens) return;
  if (p->pos + 1 < p->tokens->size) p->pos++;
}

static int is_operator_token(Token* t, const char* op) {
  if (!t || t->type != TOKEN_OPERATOR || !t->lexeme) return 0;
  return strcmp(t->lexeme, op) == 0;
}

static int is_keyword_token(Token* t, const char* kw) {
  if (!t || t->type != TOKEN_KEYWORD || !t->lexeme) return 0;
  return strcmp(t->lexeme, kw) == 0;
}

static void add_error(Parser* p, const char* msg) {
  Token* t = cur(p);
  int line = t ? t->line : 0;
  int col = t ? t->col : 0;
  char buf[512];
  snprintf(buf, sizeof(buf), "Syntax error at %d:%d: %s", line, col, msg);
  string_array_push(&p->errors, buf);
}

static int match_operator(Parser* p, const char* op) {
  Token* t = cur(p);
  if (is_operator_token(t, op)) {
    advance(p);
    return 1;
  }
  return 0;
}

static int match_keyword(Parser* p, const char* kw) {
  Token* t = cur(p);
  if (is_keyword_token(t, kw)) {
    advance(p);
    return 1;
  }
  return 0;
}

static void sync_to_semicolon(Parser* p) {
  Token* t = cur(p);
  while (t && t->type != TOKEN_EOF) {
    if (t->type == TOKEN_OPERATOR && t->lexeme && strcmp(t->lexeme, ";") == 0) {
      advance(p);
      return;
    }
    advance(p);
    t = cur(p);
  }
}

static Expr* parse_expr(Parser* p);

static Expr* parse_factor(Parser* p) {
  Token* t = cur(p);
  if (!t) return NULL;

  if (t->type == TOKEN_NUMBER) {
    int v = atoi(t->lexeme ? t->lexeme : "0");
    Expr* e = expr_number(v);
    advance(p);
    return e;
  }

  if (t->type == TOKEN_IDENTIFIER) {
    Expr* e = expr_var(t->lexeme);
    advance(p);
    return e;
  }

  if (is_operator_token(t, "(")) {
    advance(p); /* consume '(' */
    Expr* inside = parse_expr(p);
    if (!match_operator(p, ")")) {
      add_error(p, "Expected ')' after expression.");
      expr_free(inside);
      return NULL;
    }
    return inside;
  }

  add_error(p, "Expected a number, identifier, or '(' expression ')'.");
  return NULL;
}

static Expr* parse_mul(Parser* p) {
  Expr* left = parse_factor(p);
  if (!left) return NULL;

  while (1) {
    Token* t = cur(p);
    if (!t || t->type != TOKEN_OPERATOR) break;
    if (!t->lexeme) break;

    char op = 0;
    if (strcmp(t->lexeme, "*") == 0) op = '*';
    else if (strcmp(t->lexeme, "/") == 0) op = '/';
    else break;

    advance(p); /* consume op */
    Expr* right = parse_factor(p);
    if (!right) {
      expr_free(left);
      return NULL;
    }
    left = expr_binop(op, left, right);
  }

  return left;
}

static Expr* parse_add(Parser* p) {
  Expr* left = parse_mul(p);
  if (!left) return NULL;

  while (1) {
    Token* t = cur(p);
    if (!t || t->type != TOKEN_OPERATOR) break;
    if (!t->lexeme) break;

    char op = 0;
    if (strcmp(t->lexeme, "+") == 0) op = '+';
    else if (strcmp(t->lexeme, "-") == 0) op = '-';
    else break;

    advance(p); /* consume op */
    Expr* right = parse_mul(p);
    if (!right) {
      expr_free(left);
      return NULL;
    }
    left = expr_binop(op, left, right);
  }

  return left;
}

static Expr* parse_expr(Parser* p) {
  return parse_add(p);
}

static Stmt* parse_stmt(Parser* p) {
  Token* t = cur(p);
  if (!t) return NULL;

  /* Declaration: int IDENT [ '=' expr ] ';' */
  if (t->type == TOKEN_KEYWORD && is_keyword_token(t, "int")) {
    advance(p); /* consume 'int' */
    Token* id = cur(p);
    if (!id || id->type != TOKEN_IDENTIFIER) {
      add_error(p, "Expected identifier after 'int'.");
      return NULL;
    }
    char* name = id->lexeme;
    advance(p);

    Expr* init = NULL;
    if (match_operator(p, "=")) {
      init = parse_expr(p);
      if (!init) return NULL;
    }

    if (!match_operator(p, ";")) {
      add_error(p, "Expected ';' after declaration.");
      expr_free(init);
      return NULL;
    }

    return stmt_decl(name, init);
  }

  /* Return: return expr ';' */
  if (t->type == TOKEN_KEYWORD && is_keyword_token(t, "return")) {
    advance(p); /* consume 'return' */
    Expr* value = parse_expr(p);
    if (!value) return NULL;
    if (!match_operator(p, ";")) {
      add_error(p, "Expected ';' after return expression.");
      expr_free(value);
      return NULL;
    }
    return stmt_return(value);
  }

  /* Assignment: IDENT '=' expr ';' */
  if (t->type == TOKEN_IDENTIFIER) {
    char* name = t->lexeme;
    advance(p);
    if (!match_operator(p, "=")) {
      add_error(p, "Expected '=' in assignment.");
      return NULL;
    }
    Expr* value = parse_expr(p);
    if (!value) return NULL;
    if (!match_operator(p, ";")) {
      add_error(p, "Expected ';' after assignment.");
      expr_free(value);
      return NULL;
    }
    return stmt_assign(name, value);
  }

  add_error(p, "Expected a statement (declaration, assignment, or return).");
  return NULL;
}

ParserResult parser_parse(TokenArray* tokens) {
  ParserResult r;
  string_array_init(&r.errors);
  r.program = NULL;

  if (!tokens || tokens->size == 0) {
    string_array_push(&r.errors, "Syntax error: empty token stream.");
    return r;
  }

  Parser p;
  p.tokens = tokens;
  p.pos = 0;
  string_array_init(&p.errors);

  Program* prog = program_create();
  if (!prog) {
    string_array_push(&p.errors, "Parser internal error: failed to create program AST.");
    r.errors = p.errors;
    return r;
  }

  while (1) {
    Token* t = cur(&p);
    if (!t || t->type == TOKEN_EOF) break;

    Stmt* s = parse_stmt(&p);
    if (s) {
      program_add_stmt(prog, s);
    } else {
      sync_to_semicolon(&p);
      /* Attempt to continue parsing after a statement-level sync. */
    }
  }

  r.program = prog;
  r.errors = p.errors;
  return r;
}

void parser_result_free(ParserResult* r) {
  if (!r) return;
  string_array_free(&r->errors);
  r->errors.data = NULL;
  r->errors.size = 0;
  r->errors.cap = 0;
  program_free(r->program);
  r->program = NULL;
}

