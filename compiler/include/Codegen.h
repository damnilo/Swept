
#ifndef CODEGEN_H
#define CODEGEN_H

#include "Statements.h"
#include "Type.h"

int emit_program(Stmt *program, const char *c_path, Arena *arena, Diag *diag);

#endif 
