#include "tac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void tac_result_free(TacResult* r) {
  if (!r) return;
  string_array_free(&r->tac_lines);
  string_array_free(&r->errors);
  r->tac_lines.data = NULL;
  r->tac_lines.size = 0;
  r->tac_lines.cap = 0;
  r->errors.data = NULL;
  r->errors.size = 0;
  r->errors.cap = 0;
}

static char* str_dup(const char* s) {
  if (!s) return NULL;
  size_t n = strlen(s);
  char* out = (char*)malloc(n + 1);
  if (!out) {
    fprintf(stderr, "Out of memory in string dup.\n");
    exit(1);
  }
  memcpy(out, s, n + 1);
  return out;
}

static void tac_push_line(StringArray* lines, const char* line) {
  string_array_push(lines, line);
}

static char* emit_expr(Expr* e, StringArray* tac_lines, int* temp_counter, int* ok) {
  if (!e) {
    *ok = 0;
    return NULL;
  }

  if (e->kind == EXPR_NUMBER) {
    char buf[64];
    snprintf(buf, sizeof(buf), "%d", e->u.number_value);
    return str_dup(buf);
  }

  if (e->kind == EXPR_VAR) {
    return str_dup(e->u.var_name ? e->u.var_name : "");
  }

  if (e->kind == EXPR_BINOP) {
    char op = e->u.binop.op;
    char* left = emit_expr(e->u.binop.left, tac_lines, temp_counter, ok);
    if (!*ok) return NULL;
    char* right = emit_expr(e->u.binop.right, tac_lines, temp_counter, ok);
    if (!*ok) {
      free(left);
      return NULL;
    }

    int t = (*temp_counter)++;
    char temp_name[32];
    snprintf(temp_name, sizeof(temp_name), "t%d", t);

    char line[256];
    snprintf(line, sizeof(line), "%s = %s %c %s", temp_name, left, op, right);
    tac_push_line(tac_lines, line);

    free(left);
    free(right);
    return str_dup(temp_name);
  }

  *ok = 0;
  return NULL;
}

TacResult tac_generate(Program* program) {
  TacResult r;
  string_array_init(&r.tac_lines);
  string_array_init(&r.errors);

  if (!program) return r;

  int temp_counter = 1;
  int ok = 1;

  for (size_t i = 0; i < program->size; i++) {
    Stmt* s = program->stmts[i];
    if (!s) continue;

    if (s->kind == STMT_DECL) {
      if (s->u.decl.init) {
        char* value = emit_expr(s->u.decl.init, &r.tac_lines, &temp_counter, &ok);
        if (!ok) break;
        char line[256];
        snprintf(line, sizeof(line), "%s = %s", s->u.decl.name, value);
        tac_push_line(&r.tac_lines, line);
        free(value);
      }
    } else if (s->kind == STMT_ASSIGN) {
      char* value = emit_expr(s->u.assign.value, &r.tac_lines, &temp_counter, &ok);
      if (!ok) break;
      char line[256];
      snprintf(line, sizeof(line), "%s = %s", s->u.assign.name, value);
      tac_push_line(&r.tac_lines, line);
      free(value);
    } else if (s->kind == STMT_RETURN) {
      char* value = emit_expr(s->u.ret.value, &r.tac_lines, &temp_counter, &ok);
      if (!ok) break;
      char line[256];
      snprintf(line, sizeof(line), "return %s", value);
      tac_push_line(&r.tac_lines, line);
      free(value);
    }
  }

  if (!ok) {
    string_array_push(&r.errors, "TAC generation failed (internal error).");
  }

  return r;
}

