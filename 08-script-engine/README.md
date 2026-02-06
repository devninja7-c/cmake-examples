# Minimal Script Engine

A compact (~250 lines) interpreter written in C that supports variables, arithmetic, conditionals, and loops.

## Syntax

```
var x = 10
var y = x + 5

if x > 0 then
  print x
else
  print y
end

while x > 0 do
  x = x - 1
end

for i = 1 to 10 do
  print i
end
```

## Architecture Overview

```mermaid
flowchart LR
    A[Source Code] --> B[Tokenizer]
    B --> C[Parser]
    C --> D[AST]
    D --> E[Interpreter]
    E --> F[Output]
```

The engine follows a classic three-stage design:

1. **Tokenizer** - Converts source text into tokens
2. **Parser** - Builds an Abstract Syntax Tree (AST)
3. **Interpreter** - Walks the AST and executes it

## Detailed Component Diagrams

### Token Types

```mermaid
flowchart TB
    subgraph Tokens
        T_NUM[T_NUM: Numbers]
        T_ID[T_ID: Identifiers]
        T_VAR[T_VAR: var]
        T_IF[T_IF: if]
        T_THEN[T_THEN: then]
        T_ELSE[T_ELSE: else]
        T_END[T_END: end]
        T_WHILE[T_WHILE: while]
        T_FOR[T_FOR: for]
        T_TO[T_TO: to]
        T_DO[T_DO: do]
        T_PRINT[T_PRINT: print]
        T_EQ[T_EQ: ==]
        T_NE[T_NE: !=]
        T_LE[T_LE: <=]
        T_GE[T_GE: >=]
    end
```

### AST Node Types

```mermaid
flowchart TB
    subgraph "AST Nodes"
        N_NUM[N_NUM: Literal number]
        N_VAR[N_VAR: Variable reference]
        N_BIN[N_BIN: Binary operation]
        N_ASSIGN[N_ASSIGN: Assignment]
        N_IF[N_IF: Conditional]
        N_WHILE[N_WHILE: While loop]
        N_FOR[N_FOR: For loop]
        N_PRINT[N_PRINT: Print statement]
        N_SEQ[N_SEQ: Statement sequence]
    end
```

### Parser Flow (Recursive Descent)

```mermaid
flowchart TD
    block[block] --> stmt
    stmt --> |var/id| N_ASSIGN
    stmt --> |if| parse_if[parse if/then/else/end]
    stmt --> |while| parse_while[parse while/do/end]
    stmt --> |for| parse_for[parse for/to/do/end]
    stmt --> |print| parse_print[parse print expr]

    parse_if --> expr
    parse_while --> expr
    parse_for --> expr
    parse_print --> expr

    expr --> cmp
    cmp --> arith
    arith --> term
    term --> atom

    atom --> |number| N_NUM
    atom --> |identifier| N_VAR
    atom --> |parenthesis| expr
```

### Expression Precedence

```mermaid
flowchart TB
    subgraph "Lowest to Highest Precedence"
        cmp["cmp: < > == != <= >="]
        arith["arith: + -"]
        term["term: * /"]
        atom["atom: numbers, variables, (expr)"]
    end
    cmp --> arith --> term --> atom
```

### AST Example

For the code `x = 2 + 3 * 4`:

```mermaid
flowchart TB
    A[N_ASSIGN<br/>name: x] --> B[N_BIN<br/>op: +]
    B --> C[N_NUM<br/>val: 2]
    B --> D[N_BIN<br/>op: *]
    D --> E[N_NUM<br/>val: 3]
    D --> F[N_NUM<br/>val: 4]
```

### Interpreter Execution Flow

```mermaid
flowchart TD
    eval[eval node] --> check{node type?}
    check --> |N_NUM| ret_val[return value]
    check --> |N_VAR| lookup[lookup variable<br/>return value]
    check --> |N_BIN| binop[eval left<br/>eval right<br/>apply operator]
    check --> |N_ASSIGN| assign[eval right<br/>store in variable]
    check --> |N_IF| if_eval[eval condition<br/>eval body or else]
    check --> |N_WHILE| while_eval[while condition true<br/>eval body]
    check --> |N_FOR| for_eval[init var<br/>while var <= end<br/>eval body, increment]
    check --> |N_PRINT| print_eval[eval expr<br/>print result]
    check --> |N_SEQ| seq_eval[eval left<br/>eval right]
```

### Memory Layout

```mermaid
flowchart LR
    subgraph "Global State"
        vars["vars[100]<br/>name + value pairs"]
        nvar["nvar<br/>variable count"]
        src["src<br/>source pointer"]
        tok["tok<br/>current token"]
        tokval["tokval<br/>numeric value"]
        tokid["tokid[32]<br/>identifier"]
    end

    subgraph "Heap (AST Nodes)"
        node1[Node 1]
        node2[Node 2]
        node3[Node ...]
    end
```

## How It Works

### 1. Tokenizer (`next()`)

The tokenizer reads the source string character by character:

```c
static void next(void) {
    while (isspace(*src)) src++;  // Skip whitespace

    if (isdigit(*src)) { /* parse number */ }
    if (isalpha(*src)) { /* parse keyword or identifier */ }
    /* parse operators: ==, !=, <=, >=, single chars */
}
```

- Skips all whitespace (spaces, tabs, newlines)
- Recognizes numbers, identifiers, keywords, and operators
- Sets global `tok` (token type), `tokval` (numeric value), `tokid` (identifier string)

### 2. Parser (Recursive Descent)

The parser uses recursive descent with these grammar rules:

```
program  := block
block    := stmt*
stmt     := var_decl | assignment | if_stmt | while_stmt | for_stmt | print_stmt
var_decl := 'var' ID '=' expr
assignment := ID '=' expr
if_stmt  := 'if' expr 'then' block ['else' block] 'end'
while_stmt := 'while' expr 'do' block 'end'
for_stmt := 'for' ID '=' expr 'to' expr 'do' block 'end'
print_stmt := 'print' expr
expr     := cmp
cmp      := arith (('<' | '>' | '==' | '!=' | '<=' | '>=') arith)?
arith    := term (('+' | '-') term)*
term     := atom (('*' | '/') atom)*
atom     := NUMBER | ID | '(' expr ')'
```

Each grammar rule becomes a function that returns an AST node.

### 3. Interpreter (`eval()`)

The interpreter recursively walks the AST:

```c
static int eval(Node *n) {
    switch (n->type) {
    case N_NUM:   return n->val;
    case N_VAR:   return *getvar(n->name);
    case N_BIN:   return apply_op(eval(n->left), n->val, eval(n->right));
    case N_ASSIGN: *getvar(n->name) = eval(n->right); return 0;
    case N_IF:    if (eval(n->cond)) eval(n->body); else eval(n->els); return 0;
    case N_WHILE: while (eval(n->cond)) eval(n->body); return 0;
    case N_FOR:   /* init, test, increment loop */ return 0;
    case N_PRINT: printf("%d\n", eval(n->right)); return 0;
    case N_SEQ:   eval(n->left); return eval(n->right);
    }
}
```

## Limitations

### Data Types
- **Only integers** - No floating point, strings, booleans, arrays, or objects
- **32-bit signed integers** - Limited range, no overflow detection

### Variables
- **Maximum 100 variables** - Fixed array, no dynamic allocation
- **31-character names** - Identifier buffer is 32 bytes
- **Global scope only** - No local variables or functions
- **No type checking** - All variables are integers

### Control Flow
- **No `break` or `continue`** - Cannot exit loops early
- **No `return`** - No functions to return from
- **No `else if`** - Must nest if statements
- **For loop always increments by 1** - No custom step value

### Operators
- **No logical operators** - No `and`, `or`, `not`
- **No bitwise operators** - No `&`, `|`, `^`, `~`, `<<`, `>>`
- **No unary minus** - Cannot write `-x`, must use `0 - x`
- **No modulo** - No `%` operator

### Functions
- **No user-defined functions** - Only built-in `print`
- **No recursion** - Cannot call functions
- **No standard library** - Only `print` for output

### Error Handling
- **Minimal error messages** - Just "Unexpected token/statement"
- **No line numbers** - Cannot locate errors in source
- **No recovery** - Exits on first error
- **Division by zero returns 0** - Silent failure

### Memory
- **No garbage collection** - AST nodes are never freed
- **10KB source limit** - Fixed input buffer
- **No memory bounds checking** - Buffer overflows possible

### Syntax
- **No comments** - Cannot add notes to scripts
- **No string literals** - Cannot print text
- **No multi-line expressions** - Limited formatting options
- **Keywords are reserved** - Cannot use `if`, `while`, etc. as variable names

## Build & Run

```bash
mkdir build && cd build
cmake .. && make
./script ../example.script
```

Or run interactively (end with Ctrl+D):
```bash
./script
var x = 5
print x
^D
```

## Example

```
var sum = 0
for i = 1 to 10 do
  sum = sum + i
end
print sum
```

Output: `55`
