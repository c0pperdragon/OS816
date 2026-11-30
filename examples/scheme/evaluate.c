#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "evaluate.h"
#include "io.h"

// the one value to be always operated on, even by built-in functions 
Value v;  

// predefined static values 
Value Empty;
Value Undefined;
Value symbol_quote;
Value symbol_LAMBDAFUNCTION;
Value symbol_CONCATENATION;
Value symbol_define;
Value symbol_lambda;
Value symbol_if;
Value symbol_begin;
Value symbol_let;
Value symbol_set;

// built-in functions expect v to hold a list of parameters. result is also returned in v. 
// a return value of not 0 denotes an error.
typedef int (*builtinfunction) (void);

int builtin_null(void)
{
    if (!PAIR(v)) { writestring("Need argument for 'null?'"); return(1); }
    v.basic.value.u = EMPTY(H(v)) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_pair(void)
{
    if (!PAIR(v)) { writestring("Need argument for 'pair?'"); return(1); }
    v.basic.value.u = PAIR(H(v)) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_car(void)
{
    if (!PAIR(v)) { writestring("Need argument for 'car'"); return(1); }
    if (!PAIR(H(v))) { writestring("Argument for 'car' must be a pair"); return(1); }
    v = H(H(v));
    return 0;
}
int builtin_cdr(void)
{
    if (!PAIR(v)) { writestring("Need argument for 'cdr'"); return(1); }
    if (!PAIR(H(v))) { writestring("Argument for 'cdr' must be a pair"); return(1); }
    v = T(H(v));
    return 0;
}
int builtin_cons(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { writestring("Need 2 arguments for 'cons'"); return(1); }
    v = np(H(H(v)), T(H(v)));
    return 0;
}
int builtin_list(void)
{
    return 0;
}
int builtin_setcdr(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { writestring("Need 2 arguments for 'set-cdr!'"); return(1); }
    if (!PAIR(H(v))) { writestring("First argument for 'set-cdr!' must be a pair"); return(1); }
    T(H(v)) = H(T(v));
    v = Empty;
    return 0;
}
int builtin_plus(void)
{
    int sum = 0;
    while (PAIR(v))
    {
        if (!NUMBER(H(v))) { writestring("Number expected for '+'"); return(1); }
        sum += H(v).basic.value.s;
        v = T(v);
    }
    v.basic.type = TYPE_NUMBER;
    v.basic.value.s = sum;
    return 0;
}
int builtin_minus(void)
{
    int sum = 0;
    int foundone = 0;
    while (PAIR(v))
    {
        if (!NUMBER(H(v))) { writestring("Number expected for '-'"); return(1); }
        if (!foundone) { sum = H(v).basic.value.s; }
        else { sum -= H(v).basic.value.s; }
        foundone = 1;
        v = T(v);
    }
    if (!foundone) { writestring("At least one argument expected for '-'"); return(1); }        
    v.basic.type = TYPE_NUMBER;
    v.basic.value.s = sum;
    return 0;
}
int builtin_less(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { writestring("Need 2 arguments for '<'"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { writestring("Need numbers for '<'"); return(1); }
    v.basic.value.u = (H(v).basic.value.s < H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}

int builtin_lessequal(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { writestring("Need 2 arguments for '<='"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { writestring("Need numbers for '<='"); return(1); }
    v.basic.value.u = (H(v).basic.value.s <= H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_greater(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { writestring("Need 2 arguments for '>'"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { writestring("Need numbers for '>'"); return(1); }
    v.basic.value.u = (H(v).basic.value.s > H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_greaterequal(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { writestring("Need 2 arguments for '>='"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { writestring("Need numbers for '>='"); return(1); }
    v.basic.value.u = (H(v).basic.value.s >= H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_not(void)
{
    if (!PAIR(v)) { writestring("Need argument for 'not'"); return(1); }
    v.basic.value.u = (BOOL(H(v)) && (H(v).basic.value.u==0)) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_display(void)
{
    if (!PAIR(v)) { writestring("Need argument for 'display'"); return(1); }   
    writevalue(H(v));
    v = nl0();
    return 0;
}
int builtin_newline(void)
{
    writestring("\n");
    v = nl0();
    return 0;
}
int builtin_eval(void)
{
    return 2;  // Function 'eval' must be handled by evaluator directly

}
int builtin_callcc(void)
{
    return 3; // Function 'callcc' must be handled by evaluator directly
}

builtinfunction builtintable[30];
int totalbuiltin=0;
void attach_builtin(unsigned char* name, builtinfunction f)
{
    Value v;
    v.basic.type = TYPE_BUILTIN;
    v.basic.value.u = totalbuiltin;
    builtintable[totalbuiltin] = f;
    defineglobalvalue(getsymbol(name), v);
    totalbuiltin++;
}
void initialize_symbols(void)
{
    // predefined symbols
    Undefined.basic.type = TYPE_UNDEFINED;
    Empty.basic.type = TYPE_EMPTY;    
    symbol_quote = getsymbol("quote");
    symbol_LAMBDAFUNCTION = getsymbol("\243");
    symbol_CONCATENATION = getsymbol("\245");
    symbol_define = getsymbol("define");
    symbol_lambda = getsymbol("lambda");
    symbol_if = getsymbol("if");
    symbol_begin = getsymbol("begin");
    symbol_let = getsymbol("let");
    symbol_set = getsymbol("set!");
    
    // link up the built-in functions
    attach_builtin("null?", builtin_null);
    attach_builtin("pair?", builtin_pair);
    attach_builtin("car", builtin_car);
    attach_builtin("cdr", builtin_cdr);
    attach_builtin("cons", builtin_cons);
    attach_builtin("list", builtin_list);
    attach_builtin("set-cdr!", builtin_setcdr);
    attach_builtin("+", builtin_plus);
    attach_builtin("-", builtin_minus);
    attach_builtin("<", builtin_less);
    attach_builtin("<=", builtin_lessequal);
    attach_builtin(">", builtin_greater);
    attach_builtin(">=", builtin_greaterequal);
    attach_builtin("not", builtin_not);
    attach_builtin("display", builtin_display);
    attach_builtin("newline", builtin_newline);
    attach_builtin("eval", builtin_eval);
    attach_builtin("call/cc",builtin_callcc);
    attach_builtin("call-with-current-continuation", builtin_callcc);
}

int onlysymbols(Value list)
{
    while (PAIR(list))
    {
        if (!SYMBOL(H(list))) { return 0; }
    }
    return 1;
}

int run_evaluator(void)
{
    if (SYMBOL(v)) 
    {
        Value r = getvalue(v, Empty);
        if (UNDEFINED(r)) 
        {
            writestring("Undefined symbol: "); 
            writestring(getidentifier(v)); 
            return 1; 
        }
        v = r;
    }    
    return 0;
}

Value evaluate_toplevel(Value x)
{
    if (PAIR(x) && (H(x)==symbol_define))
    {
        Value tail = T(x);
        if (PAIR(tail) && PAIR(T(tail)))
        {
            Value p0 = H(tail);
            if (SYMBOL(p0))   // define a global symbol
            {
                v = H(T(tail));
                if (run_evaluator()!=0) { writestring("\n"); return Undefined; }
                defineglobalvalue(p0, v);
                return Undefined;
            }
            else if (PAIR(p0) && onlysymbols(p0))    // define a symbol as a function
            { 
                defineglobalvalue( H(p0), np(symbol_LAMBDAFUNCTION, np(Empty, np(T(p0), T(tail)) )) );
                return Undefined;
            }
        }
        writestring("Wrong syntax for 'define'\n");
        return Undefined;
    }
    else 
    {
        v = x;
        if (run_evaluator()!=0) { writestring("\n"); return Undefined; }
        else { return v; }
    }
}
