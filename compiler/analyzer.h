#pragma once

#include "token.h"
#include "ast.h"

typedef struct {
  StringArray issues; /* human-readable issue strings */
} AnalysisResult;

AnalysisResult analyze_semantics(Program* program, TokenArray* tokens);
void analysis_result_free(AnalysisResult* r);

