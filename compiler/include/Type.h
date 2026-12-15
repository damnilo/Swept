
#ifndef SWEPT_TYPE_H
#define SWEPT_TYPE_H

#include "Statements.h"

typedef enum TypeKind {
    TYPE_INT, TYPE_FLOAT, TYPE_BOOL, TYPE_CHAR, TYPE_NULL,
    TYPE_STRING, TYPE_LIST, TYPE_FUNC
} TypeKind;

struct Type {
    TypeKind kind;
    struct Type *ret;
    Param *params;
    struct Type *elem;
};

int check_program(Stmt *stmt, Arena *arena, Diag *diag);

#endif
