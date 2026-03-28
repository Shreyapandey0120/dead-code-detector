#include "analyzer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char* name;
  int assigned;
  int read;
  int pending_write; /* 1 if the most recent assignment value wasn't read yet */
} VarInfo;

static void add_issue(StringArray* issues, const char* msg) {
  string_array_push(issues, msg);
}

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

static int var_find(VarInfo* vars, size_t n, const char* name) {
  for (size_t i = 0; i < n; i++) {
    if (vars[i].name && name && strcmp(vars[i].name, name) == 0) return (int)i;
  }
  return -1;
}

static int var_add(VarInfo** vars, size_t* n, size_t* cap, const char* name) {
  if (!vars || !n || !cap) return -1;
  if (*cap == 0) {
    *cap = 8;
    *vars = (VarInfo*)malloc((*cap) * sizeof(VarInfo));
    if (!*vars) {
      fprintf(stderr, "Out of memory allocating VarInfo.\n");
      exit(1);
    }
  }
  if (*n >= *cap) {
    *cap *= 2;
    VarInfo* nv = (VarInfo*)realloc(*vars, (*cap) * sizeof(VarInfo));
    if (!nv) {
      fprintf(stderr, "Out of memory growing VarInfo.\n");
      exit(1);
    }
    *vars = nv;
  }
  VarInfo v;
  v.name = str_dup(name);
  v.assigned = 0;
  v.read = 0;
  v.pending_write = 0;
  (*vars)[*n] = v;
  int idx = (int)*n;
  (*n)++;
  return idx;
}

static void var_free_all(VarInfo* vars, size_t n) {
  if (!vars) return;
  for (size_t i = 0; i < n; i++) free(vars[i].name);
  free(vars);
}

static void visit_expr_for_reads(Expr* e, VarInfo* vars, size_t var_count, StringArray* issues) {
  if (!e) return;
  if (e->kind == EXPR_NUMBER) return;
  if (e->kind == EXPR_VAR) {
    const char* name = e->u.var_name ? e->u.var_name : "";
    int idx = var_find(vars, var_count, name);
    if (idx < 0) {
      char buf[256];
      snprintf(buf, sizeof(buf), "UNDECLARED: variable '%s' used but not declared.", name);
      add_issue(issues, buf);
      return;
    }
    vars[idx].read++;
    vars[idx].pending_write = 0; /* value read clears pending write */
    return;
  }
  if (e->kind == EXPR_BINOP) {
    visit_expr_for_reads(e->u.binop.left, vars, var_count, issues);
    visit_expr_for_reads(e->u.binop.right, vars, var_count, issues);
    return;
  }
}

AnalysisResult analyze_semantics(Program* program, TokenArray* tokens /* tokens unused for now */) {
  AnalysisResult r;
  string_array_init(&r.issues);

  (void)tokens;
  if (!program) return r;

  /* Dead code detection: find first return. */
  int return_index = -1;
  for (size_t i = 0; i < program->size; i++) {
    Stmt* s = program->stmts[i];
    if (s && s->kind == STMT_RETURN) {
      return_index = (int)i;
      break;
    }
  }

  /* Variable table built incrementally during reachable traversal. */
  VarInfo* vars = NULL;
  size_t var_count = 0;
  size_t var_cap = 0;

  /* Reachable includes the return statement itself (if any). */
  size_t reachable_end = (return_index >= 0) ? ((size_t)return_index + 1) : program->size;

  for (size_t i = 0; i < program->size; i++) {
    Stmt* s = program->stmts[i];
    if (!s) continue;

    if (return_index >= 0 && (int)i > return_index) {
      /* Unreachable statements after return. */
      char buf[256];
      snprintf(buf, sizeof(buf), "DEAD_CODE: statement %zu is unreachable after return.", i + 1);
      add_issue(&r.issues, buf);
      continue;
    }

    if (i >= reachable_end) continue;

    if (s->kind == STMT_DECL) {
      int idx = var_find(vars, var_count, s->u.decl.name);
      if (idx < 0) idx = var_add(&vars, &var_count, &var_cap, s->u.decl.name);

      if (s->u.decl.init) {
        int old_pending = vars[idx].pending_write;
        vars[idx].assigned++;
        /* Reads inside init clear pending write when used. */
        visit_expr_for_reads(s->u.decl.init, vars, var_count, &r.issues);
        if (old_pending && vars[idx].pending_write) {
          char buf[256];
          snprintf(buf, sizeof(buf), "REDUNDANT_ASSIGN: redundant assignment to '%s'.", s->u.decl.name);
          add_issue(&r.issues, buf);
        }
        vars[idx].pending_write = 1;
      }
    } else if (s->kind == STMT_ASSIGN) {
      int idx = var_find(vars, var_count, s->u.assign.name);
      if (idx < 0) {
        char buf[256];
        snprintf(buf, sizeof(buf), "UNDECLARED: variable '%s' assigned but not declared.", s->u.assign.name);
        add_issue(&r.issues, buf);
        /* Don't create it to avoid cascading unused-variable noise. */
      } else {
        int old_pending = vars[idx].pending_write;
        vars[idx].assigned++;
        if (s->u.assign.value) {
          visit_expr_for_reads(s->u.assign.value, vars, var_count, &r.issues);
        }
        /* If pending write stayed '1' after evaluating RHS, nothing read the old value. */
        if (old_pending && vars[idx].pending_write) {
          char buf[256];
          snprintf(buf, sizeof(buf), "REDUNDANT_ASSIGN: redundant assignment to '%s'.", s->u.assign.name);
          add_issue(&r.issues, buf);
        }
        vars[idx].pending_write = 1;
      }
    } else if (s->kind == STMT_RETURN) {
      visit_expr_for_reads(s->u.ret.value, vars, var_count, &r.issues);
    }
  }

  /* Unused variable detection (reachable reads only). */
  for (size_t i = 0; i < var_count; i++) {
    if (vars[i].read == 0) {
      char buf[256];
      snprintf(buf, sizeof(buf), "UNUSED: variable '%s' declared but never used.", vars[i].name);
      add_issue(&r.issues, buf);
    }
  }

  var_free_all(vars, var_count);
  return r; /* stub */
}

void analysis_result_free(AnalysisResult* r) {
  if (!r) return;
  string_array_free(&r->issues);
  r->issues.data = NULL;
  r->issues.size = 0;
  r->issues.cap = 0;
}

