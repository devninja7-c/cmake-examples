/*
 * Minimal Script Engine in C
 * Supports: variables, arithmetic, if/else, while loops, for loops, print
 *
 * Syntax example:
 *   var x = 10
 *   while x > 0 do
 *     print x
 *     x = x - 1
 *   end
 *   for i = 1 to 5 do print i end
 *   if x == 0 then print 42 end
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* Token types */
enum { T_NUM=1, T_ID, T_VAR, T_IF, T_THEN, T_ELSE, T_END, T_WHILE, T_DO,
       T_PRINT, T_FOR, T_TO, T_EQ, T_NE, T_LE, T_GE, T_EOF };

/* AST node types */
enum { N_NUM=1, N_VAR, N_BIN, N_ASSIGN, N_IF, N_WHILE, N_FOR, N_PRINT, N_SEQ };

typedef struct Node {
    int type;
    int val;
    char name[32];
    struct Node *left, *right, *cond, *body, *els, *step;
} Node;

/* Variables storage */
static struct { char name[32]; int val; } vars[100];
static int nvar = 0;

/* Tokenizer state */
static const char *src;
static int tok, tokval;
static char tokid[32];

static void next(void) {
    while (isspace(*src)) src++;
    if (!*src) { tok = T_EOF; return; }

    if (isdigit(*src)) {
        tok = T_NUM; tokval = 0;
        while (isdigit(*src)) tokval = tokval * 10 + (*src++ - '0');
        return;
    }

    if (isalpha(*src) || *src == '_') {
        char *p = tokid;
        while (isalnum(*src) || *src == '_') *p++ = *src++;
        *p = 0;
        if (!strcmp(tokid, "var")) tok = T_VAR;
        else if (!strcmp(tokid, "if")) tok = T_IF;
        else if (!strcmp(tokid, "then")) tok = T_THEN;
        else if (!strcmp(tokid, "else")) tok = T_ELSE;
        else if (!strcmp(tokid, "end")) tok = T_END;
        else if (!strcmp(tokid, "while")) tok = T_WHILE;
        else if (!strcmp(tokid, "do")) tok = T_DO;
        else if (!strcmp(tokid, "for")) tok = T_FOR;
        else if (!strcmp(tokid, "to")) tok = T_TO;
        else if (!strcmp(tokid, "print")) tok = T_PRINT;
        else tok = T_ID;
        return;
    }

    if (*src == '=' && src[1] == '=') { src += 2; tok = T_EQ; return; }
    if (*src == '!' && src[1] == '=') { src += 2; tok = T_NE; return; }
    if (*src == '<' && src[1] == '=') { src += 2; tok = T_LE; return; }
    if (*src == '>' && src[1] == '=') { src += 2; tok = T_GE; return; }

    tok = *src++;
}

static Node *mknode(int type) {
    Node *n = calloc(1, sizeof(Node));
    n->type = type;
    return n;
}

/* Parser - recursive descent */
static Node *expr(void);
static Node *stmt(void);

static Node *atom(void) {
    Node *n;
    if (tok == T_NUM) {
        n = mknode(N_NUM); n->val = tokval; next();
    } else if (tok == T_ID) {
        n = mknode(N_VAR); strcpy(n->name, tokid); next();
    } else if (tok == '(') {
        next(); n = expr();
        if (tok == ')') next();
    } else {
        fprintf(stderr, "Unexpected token\n"); exit(1);
    }
    return n;
}

static Node *term(void) {
    Node *n = atom();
    while (tok == '*' || tok == '/') {
        Node *op = mknode(N_BIN); op->val = tok;
        next(); op->left = n; op->right = atom(); n = op;
    }
    return n;
}

static Node *arith(void) {
    Node *n = term();
    while (tok == '+' || tok == '-') {
        Node *op = mknode(N_BIN); op->val = tok;
        next(); op->left = n; op->right = term(); n = op;
    }
    return n;
}

static Node *cmp(void) {
    Node *n = arith();
    if (tok == '<' || tok == '>' || tok == T_EQ || tok == T_NE || tok == T_LE || tok == T_GE) {
        Node *op = mknode(N_BIN); op->val = tok;
        next(); op->left = n; op->right = arith(); n = op;
    }
    return n;
}

static Node *expr(void) { return cmp(); }

static Node *block(void) {
    Node *seq = NULL, *tail = NULL;
    while (tok != T_END && tok != T_ELSE && tok != T_EOF) {
        Node *s = stmt();
        if (!seq) { seq = tail = s; }
        else { Node *n = mknode(N_SEQ); n->left = tail; n->right = s; tail = n; seq = n; }
    }
    return seq;
}

static Node *stmt(void) {
    Node *n;
    if (tok == T_VAR) {
        next();
        n = mknode(N_ASSIGN); strcpy(n->name, tokid);
        next(); /* id */
        if (tok == '=') next();
        n->right = expr();
    } else if (tok == T_ID) {
        n = mknode(N_ASSIGN); strcpy(n->name, tokid);
        next();
        if (tok == '=') next();
        n->right = expr();
    } else if (tok == T_IF) {
        next();
        n = mknode(N_IF);
        n->cond = expr();
        if (tok == T_THEN) next();
        n->body = block();
        if (tok == T_ELSE) { next(); n->els = block(); }
        if (tok == T_END) next();
    } else if (tok == T_WHILE) {
        next();
        n = mknode(N_WHILE);
        n->cond = expr();
        if (tok == T_DO) next();
        n->body = block();
        if (tok == T_END) next();
    } else if (tok == T_FOR) {
        next();
        n = mknode(N_FOR);
        strcpy(n->name, tokid); next(); /* loop var */
        if (tok == '=') next();
        n->left = expr();  /* start value */
        if (tok == T_TO) next();
        n->right = expr(); /* end value */
        if (tok == T_DO) next();
        n->body = block();
        if (tok == T_END) next();
    } else if (tok == T_PRINT) {
        next();
        n = mknode(N_PRINT);
        n->right = expr();
    } else {
        fprintf(stderr, "Unexpected statement\n"); exit(1);
    }
    return n;
}

/* Variable lookup/set */
static int *getvar(const char *name) {
    for (int i = 0; i < nvar; i++)
        if (!strcmp(vars[i].name, name)) return &vars[i].val;
    strcpy(vars[nvar].name, name);
    return &vars[nvar++].val;
}

/* Interpreter */
static int eval(Node *n) {
    if (!n) return 0;
    switch (n->type) {
    case N_NUM: return n->val;
    case N_VAR: return *getvar(n->name);
    case N_BIN: {
        int l = eval(n->left), r = eval(n->right);
        switch (n->val) {
        case '+': return l + r;
        case '-': return l - r;
        case '*': return l * r;
        case '/': return r ? l / r : 0;
        case '<': return l < r;
        case '>': return l > r;
        case T_EQ: return l == r;
        case T_NE: return l != r;
        case T_LE: return l <= r;
        case T_GE: return l >= r;
        }
    }
    case N_ASSIGN: *getvar(n->name) = eval(n->right); return 0;
    case N_IF: if (eval(n->cond)) eval(n->body); else eval(n->els); return 0;
    case N_WHILE: while (eval(n->cond)) eval(n->body); return 0;
    case N_FOR: {
        int *v = getvar(n->name), end = eval(n->right);
        for (*v = eval(n->left); *v <= end; (*v)++) eval(n->body);
        return 0;
    }
    case N_PRINT: printf("%d\n", eval(n->right)); return 0;
    case N_SEQ: eval(n->left); return eval(n->right);
    }
    return 0;
}

/* Main */
int main(int argc, char **argv) {
    char buf[10000];
    FILE *f = argc > 1 ? fopen(argv[1], "r") : stdin;
    if (!f) { perror("fopen"); return 1; }

    size_t len = fread(buf, 1, sizeof(buf)-1, f);
    buf[len] = 0;
    if (f != stdin) fclose(f);

    src = buf;
    next();

    Node *prog = block();
    eval(prog);

    return 0;
}
