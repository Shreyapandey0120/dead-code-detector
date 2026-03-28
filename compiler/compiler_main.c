#include "analyzer.h"
#include "lexer.h"
#include "parser.h"
#include "tac.h"
#include "token.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* read_entire_file(const char* path) {
  FILE* f = fopen(path, "rb");
  if (!f) return NULL;
  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return NULL;
  }
  long sz = ftell(f);
  if (sz < 0) {
    fclose(f);
    return NULL;
  }
  rewind(f);
  char* buf = (char*)malloc((size_t)sz + 1);
  if (!buf) {
    fclose(f);
    return NULL;
  }
  size_t got = fread(buf, 1, (size_t)sz, f);
  (void)got;
  buf[sz] = '\0';
  fclose(f);
  return buf;
}

static void escape_json_string(FILE* f, const char* s) {
  for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
    unsigned char c = *p;
    switch (c) {
      case '\"': fputs("\\\"", f); break;
      case '\\': fputs("\\\\", f); break;
      case '\b': fputs("\\b", f); break;
      case '\f': fputs("\\f", f); break;
      case '\n': fputs("\\n", f); break;
      case '\r': fputs("\\r", f); break;
      case '\t': fputs("\\t", f); break;
      default:
        if (c < 0x20) fprintf(f, "\\u%04x", c);
        else fputc((int)c, f);
    }
  }
}

static int starts_with(const char* s, const char* prefix) {
  if (!s || !prefix) return 0;
  size_t n = strlen(prefix);
  return strncmp(s, prefix, n) == 0;
}

static int count_binops_expr(Expr* e) {
  if (!e) return 0;
  if (e->kind == EXPR_BINOP) {
    return 1 + count_binops_expr(e->u.binop.left) + count_binops_expr(e->u.binop.right);
  }
  return 0;
}

static void write_analysis_json(const char* out_path,
                                 TokenArray* tokens,
                                 StringArray* syntax_errors,
                                 StringArray* tac_lines,
                                 StringArray* issues,
                                 int lexical_error_count,
                                 size_t num_statements,
                                 int num_binops) {
  FILE* f = fopen(out_path, "wb");
  if (!f) {
    fprintf(stderr, "Failed to write JSON output: %s\n", out_path);
    return;
  }

  /* Numeric metrics: keep it simple for the first version. */
  size_t token_count = tokens ? tokens->size : 0;
  size_t tac_count = tac_lines ? tac_lines->size : 0;
  size_t issue_count = issues ? issues->size : 0;
  size_t syntax_error_count = syntax_errors ? syntax_errors->size : 0;

  size_t undeclared_issue_count = 0;
  size_t unused_issue_count = 0;
  size_t dead_code_issue_count = 0;
  size_t redundant_assign_issue_count = 0;
  if (issues) {
    for (size_t i = 0; i < issues->size; i++) {
      const char* msg = issues->data[i];
      if (!msg) continue;
      if (starts_with(msg, "UNDECLARED:")) undeclared_issue_count++;
      else if (starts_with(msg, "UNUSED:")) unused_issue_count++;
      else if (starts_with(msg, "DEAD_CODE:")) dead_code_issue_count++;
      else if (starts_with(msg, "REDUNDANT_ASSIGN:")) redundant_assign_issue_count++;
    }
  }

  fprintf(f, "{\n");

  fprintf(f, "  \"tokens\": [\n");
  if (tokens && tokens->size > 0) {
    for (size_t i = 0; i < tokens->size; i++) {
      Token* t = &tokens->data[i];
      fprintf(f, "    {\"type\":\"%s\",\"lexeme\":\"", token_type_to_string(t->type));
      escape_json_string(f, t->lexeme ? t->lexeme : "");
      fprintf(f, "\",\"line\":%d,\"col\":%d}", t->line, t->col);
      fprintf(f, "%s\n", (i + 1 < tokens->size) ? "," : "");
    }
  }
  fprintf(f, "  ],\n");

  fprintf(f, "  \"syntax_errors\": [\n");
  if (syntax_errors && syntax_errors->size > 0) {
    for (size_t i = 0; i < syntax_errors->size; i++) {
      fprintf(f, "    \"");
      escape_json_string(f, syntax_errors->data[i]);
      fprintf(f, "\"%s\n", (i + 1 < syntax_errors->size) ? "," : "");
    }
  }
  fprintf(f, "  ],\n");

  fprintf(f, "  \"tac\": [\n");
  if (tac_lines && tac_lines->size > 0) {
    for (size_t i = 0; i < tac_lines->size; i++) {
      fprintf(f, "    \"");
      escape_json_string(f, tac_lines->data[i]);
      fprintf(f, "\"%s\n", (i + 1 < tac_lines->size) ? "," : "");
    }
  }
  fprintf(f, "  ],\n");

  fprintf(f, "  \"issues\": [\n");
  if (issues && issues->size > 0) {
    for (size_t i = 0; i < issues->size; i++) {
      fprintf(f, "    \"");
      escape_json_string(f, issues->data[i]);
      fprintf(f, "\"%s\n", (i + 1 < issues->size) ? "," : "");
    }
  }
  fprintf(f, "  ],\n");

  fprintf(f, "  \"metrics\": {\n");
  fprintf(f, "    \"num_lexical_errors\": %d,\n", lexical_error_count);
  fprintf(f, "    \"num_syntax_errors\": %zu,\n", syntax_error_count);
  fprintf(f, "    \"num_issues\": %zu,\n", issue_count);
  fprintf(f, "    \"num_undeclared_issues\": %zu,\n", undeclared_issue_count);
  fprintf(f, "    \"num_unused_issues\": %zu,\n", unused_issue_count);
  fprintf(f, "    \"num_dead_code_issues\": %zu,\n", dead_code_issue_count);
  fprintf(f, "    \"num_redundant_assign_issues\": %zu,\n", redundant_assign_issue_count);
  fprintf(f, "    \"num_tac_lines\": %zu,\n", tac_count);
  fprintf(f, "    \"num_tokens\": %zu,\n", token_count);
  fprintf(f, "    \"num_statements\": %zu,\n", num_statements);
  fprintf(f, "    \"num_binops\": %d\n", num_binops);
  fprintf(f, "  }\n");

  fprintf(f, "}\n");
  fclose(f);
}

int main(int argc, char** argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <input_file> [output_json_path]\n", argv[0]);
    return 2;
  }
  const char* input_path = argv[1];
  const char* out_json = (argc >= 3) ? argv[2] : "analysis.json";

  char* src = read_entire_file(input_path);
  if (!src) {
    fprintf(stderr, "Failed to read input file: %s\n", input_path);
    return 2;
  }

  LexerResult lex = lexer_tokenize(src);
  ParserResult parse = parser_parse(&lex.tokens);
  TacResult tac = tac_generate(parse.program);
  AnalysisResult an = analyze_semantics(parse.program, &lex.tokens);

  size_t stmt_count = parse.program ? parse.program->size : 0;
  int binop_count = 0;
  if (parse.program) {
    for (size_t i = 0; i < parse.program->size; i++) {
      Stmt* s = parse.program->stmts[i];
      if (!s) continue;
      if (s->kind == STMT_DECL && s->u.decl.init) binop_count += count_binops_expr(s->u.decl.init);
      else if (s->kind == STMT_ASSIGN && s->u.assign.value) binop_count += count_binops_expr(s->u.assign.value);
      else if (s->kind == STMT_RETURN && s->u.ret.value) binop_count += count_binops_expr(s->u.ret.value);
    }
  }

  write_analysis_json(out_json,
                      &lex.tokens,
                      &parse.errors,
                      &tac.tac_lines,
                      &an.issues,
                      (int)lex.errors.size,
                      stmt_count,
                      binop_count);

  /* Clean CLI output */
  printf("LEXICAL ANALYSIS\n");
  printf("- Tokens: %zu\n", lex.tokens.size);
  if (lex.errors.size == 0) printf("- Lexical errors: none\n");
  else {
    printf("- Lexical errors:\n");
    for (size_t i = 0; i < lex.errors.size; i++) printf("  %s\n", lex.errors.data[i]);
  }

  printf("\nSYNTAX\n");
  if (parse.errors.size == 0) printf("- Syntax errors: none\n");
  else {
    printf("- Syntax errors:\n");
    for (size_t i = 0; i < parse.errors.size; i++) printf("  %s\n", parse.errors.data[i]);
  }

  printf("\nTAC\n");
  if (tac.tac_lines.size == 0) printf("- TAC: none\n");
  else {
    for (size_t i = 0; i < tac.tac_lines.size; i++) printf("- %s\n", tac.tac_lines.data[i]);
  }

  printf("\nISSUES\n");
  if (an.issues.size == 0) printf("- Issues: none\n");
  else {
    for (size_t i = 0; i < an.issues.size; i++) printf("- %s\n", an.issues.data[i]);
  }

  printf("\nSCORE\n");
  printf("- N/A (predicted in Python ML stage)\n");
  printf("\nJSON OUTPUT\n");
  printf("- Wrote: %s\n", out_json);

  lexer_result_free(&lex);
  parser_result_free(&parse);
  tac_result_free(&tac);
  analysis_result_free(&an);
  free(src);

  return 0;
}

