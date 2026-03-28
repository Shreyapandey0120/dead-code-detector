#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* str_dup(const char* s) {
  if (!s) return NULL;
  size_t n = strlen(s);
  char* out = (char*)malloc(n + 1);
  if (!out) {
    fprintf(stderr, "Out of memory duplicating string.\n");
    exit(1);
  }
  memcpy(out, s, n + 1);
  return out;
}

Program* program_create(void) {
  Program* p = (Program*)malloc(sizeof(Program));
  if (!p) return NULL;
  p->stmts = NULL;
  p->size = 0;
  p->cap = 0;
  return p;
}

void program_add_stmt(Program* p, Stmt* s) {
  if (!p || !s) return;
  if (p->cap == p->size) {
    size_t new_cap = p->cap ? p->cap * 2 : 8;
    Stmt** new_stmts = (Stmt**)realloc(p->stmts, new_cap * sizeof(Stmt*));
    if (!new_stmts) {
      fprintf(stderr, "Out of memory resizing statement list.\n");
      exit(1);
    }
    p->stmts = new_stmts;
    p->cap = new_cap;
  }
  p->stmts[p->size++] = s;
}

Expr* expr_number(int v) {
  Expr* e = (Expr*)malloc(sizeof(Expr));
  if (!e) return NULL;
  e->kind = EXPR_NUMBER;
  e->u.number_value = v;
  return e;
}

Expr* expr_var(const char* name) {
  Expr* e = (Expr*)malloc(sizeof(Expr));
  if (!e) return NULL;
  e->kind = EXPR_VAR;
  e->u.var_name = str_dup(name);
  return e;
}

Expr* expr_binop(char op, Expr* left, Expr* right) {
  Expr* e = (Expr*)malloc(sizeof(Expr));
  if (!e) return NULL;
  e->kind = EXPR_BINOP;
  e->u.binop.op = op;
  e->u.binop.left = left;
  e->u.binop.right = right;
  return e;
}

Stmt* stmt_decl(const char* name, Expr* init) {
  Stmt* s = (Stmt*)malloc(sizeof(Stmt));
  if (!s) return NULL;
  s->kind = STMT_DECL;
  s->u.decl.name = str_dup(name);
  s->u.decl.init = init;
  return s;
}

Stmt* stmt_assign(const char* name, Expr* value) {
  Stmt* s = (Stmt*)malloc(sizeof(Stmt));
  if (!s) return NULL;
  s->kind = STMT_ASSIGN;
  s->u.assign.name = str_dup(name);
  s->u.assign.value = value;
  return s;
}

Stmt* stmt_return(Expr* value) {
  Stmt* s = (Stmt*)malloc(sizeof(Stmt));
  if (!s) return NULL;
  s->kind = STMT_RETURN;
  s->u.ret.value = value;
  return s;
}

static void free_expr(Expr* e) {
  if (!e) return;
  if (e->kind == EXPR_VAR) {
    free(e->u.var_name);
  } else if (e->kind == EXPR_BINOP) {
    free_expr(e->u.binop.left);
    free_expr(e->u.binop.right);
  }
  free(e);
}

static void free_stmt(Stmt* s) {
  if (!s) return;
  switch (s->kind) {
    case STMT_DECL:
      free(s->u.decl.name);
      free_expr(s->u.decl.init);
      break;
    case STMT_ASSIGN:
      free(s->u.assign.name);
      free_expr(s->u.assign.value);
      break;
    case STMT_RETURN:
      free_expr(s->u.ret.value);
      break;
    default:
      break;
  }
  free(s);
}

void expr_free(Expr* e) { free_expr(e); }
void stmt_free(Stmt* s) { free_stmt(s); }

void program_free(Program* p) {
  if (!p) return;
  for (size_t i = 0; i < p->size; i++) {
    free_stmt(p->stmts[i]);
  }
  free(p->stmts);
  free(p);
}

