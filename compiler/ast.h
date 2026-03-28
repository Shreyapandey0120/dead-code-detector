#pragma once

#include <stddef.h>

typedef enum {
  EXPR_NUMBER,
  EXPR_VAR,
  EXPR_BINOP
} ExprKind;

typedef struct Expr Expr;

typedef enum {
  STMT_DECL,
  STMT_ASSIGN,
  STMT_RETURN
} StmtKind;

typedef struct Stmt Stmt;
typedef struct Program Program;

struct Expr {
  ExprKind kind;
  union {
    int number_value;
    char* var_name; /* heap-owned */
    struct {
      char op; /* '+', '-', '*', '/' */
      Expr* left;
      Expr* right;
    } binop;
  } u;
};

struct Stmt {
  StmtKind kind;
  union {
    struct {
      char* name; /* heap-owned */
      Expr* init; /* may be NULL */
    } decl;
    struct {
      char* name; /* heap-owned */
      Expr* value;
    } assign;
    struct {
      Expr* value;
    } ret;
  } u;
};

struct Program {
  Stmt** stmts;
  size_t size;
  size_t cap;
};

Program* program_create(void);
void program_add_stmt(Program* p, Stmt* s);

Expr* expr_number(int v);
Expr* expr_var(const char* name);
Expr* expr_binop(char op, Expr* left, Expr* right);

Stmt* stmt_decl(const char* name, Expr* init);
Stmt* stmt_assign(const char* name, Expr* value);
Stmt* stmt_return(Expr* value);

void program_free(Program* p);

void expr_free(Expr* e);
void stmt_free(Stmt* s);

