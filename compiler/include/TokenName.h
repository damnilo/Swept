
#include "Token.h"


char *token_name(TokenType type)
{
    switch (type) {
    case L_PAREN: return "lparen";
    case R_PAREN: return "rparen";
    case L_BRACE: return "lbrace";
    case R_BRACE: return "rbrace";
    case L_SQUARED: return "lsquared";
    case R_SQUARED: return "rsquared";
    case COMMA: return "comma";
    case DOT: return "dot";
    case MINUS: return "minus";
    case PLUS: return "plus";
    case SEMICOLON: return "semicolon";
    case SLASH: return "slash";
    case STAR: return "star";
    case MATMUL: return "matmul";
    case MOD: return "mod";
    case COLON: return "colon";
    case COMMENT: return "comment";
    case ML_COMMENT: return "ml_comment";
    case ARROW: return "arrow";
    case BANG: return "bang";
    case BANG_EQUAL: return "bang_equal";
    case EQUAL: return "equal";
    case EQUAL_EQUAL: return "equal_equal";
    case LESS: return "less";
    case LESS_EQUAL: return "less_equal";
    case GREATER: return "greater";
    case GREATER_EQUAL: return "greater_equal";
    case IDENTIFIER: return "identifier";
    case STRING: return "string";
    case FSTRING_START: return "fstring_start";
    case FSTRING_TEXT: return "fstring_text";
    case FSTRING_END: return "fstring_end";
    case CHAR: return "char";
    case FLOAT: return "float";
    case INT: return "int";
    case AND: return "and";
    case CLASS: return "class";
    case ELSE: return "else";
    case FALSE: return "false";
    case FUNC: return "func";
    case FOR: return "for";
    case IF: return "if";
    case TOK_NULL: return "null";
    case OR: return "or";
    case RETURN: return "return";
    case SUPER: return "super";
    case THIS: return "this";
    case TRUE: return "true";
    case LET: return "let";
    case WHILE: return "while";
    case FOR_EACH: return "foreach";
    case CONST: return "const";
    case IN: return "in";
    case SHAPE: return "shape";
    case MODEL: return "model";
    case INCLUDE: return "include";
    case TOK_EOF: return "eof";
    }

    return "unknown";
}