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
Value Number[10];
Value symbol_quote;
Value symbol_LAMBDAFUNCTION;
Value symbol_CONTINUATION;
Value symbol_define;
Value symbol_lambda;
Value symbol_if;
Value symbol_begin;
Value symbol_let;
Value symbol_set;

// built-in functions expect v to hold a list of parameters. result is also returned in v. 
// note: the pairs for the parameter list itself must not be leaked, so they can be instantly recycled.
// a return value of 0 means OK, otherwise ther was an error.
typedef int (*builtinfunction) (void);

int builtin_null(void)
{
    if (!PAIR(v)) { printf("Need argument for 'null?'"); return(1); }
    v.basic.value.u = EMPTY(H(v)) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_pair(void)
{
    if (!PAIR(v)) { printf("Need argument for 'pair?'"); return(1); }
    v.basic.value.u = PAIR(H(v)) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_car(void)
{
    if (!PAIR(v)) { printf("Need argument for 'car'"); return(1); }
    if (!PAIR(H(v))) { printf("Argument for 'car' must be a pair"); return(1); }
    v = H(H(v));
    return 0;
}
int builtin_cdr(void)
{
    if (!PAIR(v)) { printf("Need argument for 'cdr'"); return(1); }
    if (!PAIR(H(v))) { printf("Argument for 'cdr' must be a pair"); return(1); }
    v = T(H(v));
    return 0;
}
int builtin_cons(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { printf("Need 2 arguments for 'cons'"); return(1); }
    v = np(H(v), H(T(v)));
    return 0;
}
int builtin_list(void)
{
    if (PAIR(v))  // only do something, if having any parameters at all
    {
        // make a copy, so the original parameter list can be recycled
        Value latest = nl1(H(v));
        Value tail = T(v);
        v = latest;
        while (PAIR(tail))
        {
            Value new = nl1(H(tail));
            tail = T(tail);
            T(latest) = new;
            latest = new;
        }
    }
    return 0;
}
int builtin_setcdr(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { printf("Need 2 arguments for 'set-cdr!'"); return(1); }
    if (!PAIR(H(v))) { printf("First argument for 'set-cdr!' must be a pair"); return(1); }
    T(H(v)) = H(T(v));
    v = Empty;
    return 0;
}
int builtin_plus(void)
{
    int sum = 0;
    while (PAIR(v))
    {
        if (!NUMBER(H(v))) { printf("Number expected for '+'"); return(1); }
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
        if (!NUMBER(H(v))) { printf("Number expected for '-'"); return(1); }
        if (!foundone) { sum = H(v).basic.value.s; }
        else { sum -= H(v).basic.value.s; }
        foundone = 1;
        v = T(v);
    }
    if (!foundone) { printf("At least one argument expected for '-'"); return(1); }        
    v.basic.type = TYPE_NUMBER;
    v.basic.value.s = sum;
    return 0;
}
int builtin_less(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { printf("Need 2 arguments for '<'"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { printf("Need numbers for '<'"); return(1); }
    v.basic.value.u = (H(v).basic.value.s < H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_lessequal(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { printf("Need 2 arguments for '<='"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { printf("Need numbers for '<='"); return(1); }
    v.basic.value.u = (H(v).basic.value.s <= H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_greater(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { printf("Need 2 arguments for '>'"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { printf("Need numbers for '>'"); return(1); }
    v.basic.value.u = (H(v).basic.value.s > H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_greaterequal(void)
{
    if (!PAIR(v) || !PAIR(T(v))) { printf("Need 2 arguments for '>='"); return(1); }
    if (!NUMBER(H(v)) || !NUMBER(H(T(v)))) { printf("Need numbers for '>='"); return(1); }
    v.basic.value.u = (H(v).basic.value.s >= H(T(v)).basic.value.s) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_not(void)
{
    if (!PAIR(v)) { printf("Need argument for 'not'"); return(1); }
    v.basic.value.u = (BOOL(H(v)) && (H(v).basic.value.u==0)) ? 1 : 0;
    v.basic.type = TYPE_BOOL;
    return 0;
}
int builtin_display(void)
{
    if (!PAIR(v)) { printf("Need argument for 'display'"); return(1); }   
    writevalue(H(v));
    v = Empty;
    return 0;
}
int builtin_newline(void)
{
    printf("\n");
    v = Empty;
    return 0;
}
int builtin_exit(void)
{
    exit(0);
    v = Empty;
    return 0;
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
    int i;
    // predefined constants
    Undefined.basic.type = TYPE_UNDEFINED;
    Empty.basic.type = TYPE_EMPTY;    
    for (i=0; i<10; i++) 
    {
        Number[i].basic.type = TYPE_NUMBER;
        Number[i].basic.value.s = i;
    } 
    symbol_quote = getsymbol("quote");
    symbol_LAMBDAFUNCTION = getsymbol("\243");
    symbol_CONTINUATION = getsymbol("\245");
    symbol_define = getsymbol("define");
    symbol_lambda = getsymbol("lambda");
    symbol_if = getsymbol("if");
    symbol_begin = getsymbol("begin");
    symbol_let = getsymbol("let");
    symbol_set = getsymbol("set!");
    
    // link up the built-in functions
    totalbuiltin=0;
    attach_builtin("eval", 0);      // always index 0. must be handled by evaluator directly.
    attach_builtin("call/cc", 0);   // always index 1. must be handled by evaluator directly.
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
    attach_builtin("exit", builtin_exit);
    // add function name alias
    defineglobalvalue(getsymbol("call-with-current-continuation"), getvalue(getsymbol("call/cc"),Empty));
}

int onlysymbols(Value list)
{
    while (PAIR(list))
    {
        if (!SYMBOL(H(list))) { return 0; }
        list = T(list);
    }
    return 1;
}

int run_evaluator(void)
{
#define POP(x) x=H(s);s=T(s)
#define POPINT(x) x=H(s).basic.value.s;s=T(s)
#define PUSH(x) s=np(x,s)
#define PUSHINT(x) s=np(Number[x],s)
    Value environment = Empty;  // current variable environment
    Value s = np(Number[0],Empty);   // stack structure used by operations to know where to continue 
    int l = 1; // initial state of the state machine    
    for (;;)   // run until hitting the prepared '0' on the stack
    {
        switch(l)          
        { 
        case 1:   // evaluate v and continue according to stack after that
            // symbol look-up, either local or global environments
            if (SYMBOL(v))
            {
                Value r = getvalue(v,environment);
                if (UNDEFINED(r)) 
                { 
                    printf("Undefined symbol %s",getidentifier(v));
                    return 1;
                }
                v = r;
                POPINT(l);
                continue;               
            }
            // list evaluation
            else if (PAIR(v))
            {                
                Value head = H(v);
                Value tail = T(v);
                // some syntax contructs start with a hardcoded symbol
                if (head==symbol_quote) 
                {
                    if (! PAIR(tail)) { printf("Wrong syntax for 'quote'"); return 1; }
                    v = H(tail);
                    POPINT(l); 
                    continue;
                }
                else if (head==symbol_lambda)   // define a lambda function
                {
                    if (!( PAIR(tail) && PAIR(T(tail)) && onlysymbols(H(tail)) )) { printf("Wrong syntax for 'lambda'"); return 1; }
                    v = np(symbol_LAMBDAFUNCTION, np(environment, np(H(tail), T(tail)) ));   
                    POPINT(l);
                    continue;
                } 
                else if (head==symbol_begin)
                {
                    if (! PAIR(tail)) { printf("Wrong syntax for 'begin'"); return 1; }
                    v = tail;
                    l = 2;
                    continue;
                }
                else if (head==symbol_if)    // if-clause
                {                
                    if (! (PAIR(tail) && PAIR(T(tail))) ) { printf("Wrong syntax for 'if'"); return 1; }
                    PUSH(T(tail)); // list containing the true and false branches
                    PUSHINT(4);    // where to continue after evaluating condition
                    v = H(tail);   // the condition needs to be evaluated first
                    l = 1;
                    continue;                    
                }
                else if (head==symbol_set)
                {
                    if (! (PAIR(tail) && SYMBOL(H(tail)) && PAIR(T(tail))) ) { printf("Wrong syntax for 'set!'"); return 1; }
                    PUSH(H(tail));   // the symbol that needs to be set
                    PUSHINT(5);      // where to continue after evaluation
                    v = H(T(tail));
                    l = 1;
                    continue;
                }
                else if (head==symbol_let)
                {
                    Value vardef;
                    if (!( PAIR(tail) && PAIR(T(tail)) && PAIR(H(tail)) )) { printf("Wrong syntax for 'let'"); return 1; }
                    vardef = H(H(tail));
                    if (!( PAIR(vardef) && PAIR(T(vardef)) && SYMBOL(H(vardef)) )) { printf("Wrong syntax for variable declarator in 'let'"); return 1; }                  
                    PUSH(T(tail));      // expressions to be evaluated later with the new bindings
                    PUSH(T(H(tail)));   // list of remaining variable definition blocks, if any
                    PUSH(H(vardef));    // symbol that will be added to environment
                    PUSH(environment);  // the environment (state 6 will not know if it was already extended)
                    PUSHINT(6);         // second half of 'let'                      
                    v = H(T(vardef));   // expression, whose value will be used for the symbol
                    l = 1;
                    continue;
                }
                // other functions evaluate all parameters before the call                
                else 
                {                    
                    PUSH(tail);     // tail
                    PUSH(Empty);    // arguments
                    PUSH(Empty);    // lastarg
                    PUSHINT(8);      // second state of general function argument evaluation
                    v = head;
                    l = 1;
                    continue;
                }
            }
            // everything else just evaluates to itself
            else 
            {
                POPINT(l);
                continue;
            }
        case 2:     // evaluate all elements of a list in sequence, the last returns its value
            if (PAIR(T(v)))     // not yet reached the last expression     
            {            
                PUSH(T(v));     // memorize remainder of the list to evaluate
                PUSHINT(3);      // where to continue after evaluation
                v = H(v);        // what to evaluate
                l = 1;
                continue;
            }
            else   // last expression
            {
                v = H(v);
                l = 1;
                continue;     // proper tail-end recursion   
            }
        case 3:   // after evaluation of a list item
            POP(v);
            l = 2;
            continue;                
        case 4:   // second part of if
        {
            Value tail;    
            POP(tail);
            if (!( BOOL(v) && (v.basic.value.s==0) ))
            {
                v = H(tail);
                l = 1;
                continue;    // proper tail-end recursion
            }
            else if (PAIR(T(tail))) 
            {
                v = T(tail);  
                l = 2;
                continue;    // proper tail-end recursion
            }
            else
            {
                v = Empty;    // evaluates to None if condition is false and no else branch
                POPINT(l);
                continue;
            }
        }
        case 5:   // second part of set!
        {
            Value sym;
            POP(sym);
            if (setvalue(sym,v,environment)) { printf("Undefined symbol %s", getidentifier(sym)); return 1; }
            v = Empty;
            POPINT(l);
            continue;
        }
        case 6:   // second part of let
        {
            Value newenvironment,sym,varlist;
            POP(newenvironment);     // possibly already extended environment
            POP(sym);                // the symbol that is set
            POP(varlist);            // list of the remaining variable definition blocks 
                                     // list of expressions to be evaluated remains on the stack            
            newenvironment = np( np(sym, v), newenvironment );  // extend the new environment
            if (PAIR(varlist))  // have more variables to initialize
            {
                Value vardef = H(varlist);
                varlist = T(varlist);
                if (!( PAIR(vardef) && PAIR(T(vardef)) && SYMBOL(H(vardef)) )) { printf("Wrong syntax for variable declarator in 'let'"); return 1; }
                PUSH(varlist);       // remaining variable definition blocks    
                PUSH(H(vardef));     // symbol that will be added to environment
                PUSH(newenvironment);// the extended environment
                PUSHINT(6);          // second half of 'let'                      
                v=H(T(vardef));
                l = 1;
                continue;
            }
            else
            {
                POP(v);     // list of expressions to be evaluated is finally taken from stack
                PUSH(environment); // insert intermediate state to restore environment later
                PUSHINT(9);
                environment = newenvironment;
                l = 2;
                continue;
            }
        }
        case 8:    // second part of general function evaluation
        {
            Value lastarg,arguments,tail,func;
            POP(lastarg);
            POP(arguments);
            POP(tail);
            // collect function and arguments
            if EMPTY(arguments) 
            {
                arguments = nl1(v);
                lastarg = arguments;
            }
            else
            {
                T(lastarg)= nl1(v);
                lastarg = T(lastarg);
            }
            // if need to evaluate more arguments (pass variables through stack)
            if (PAIR(tail))
            {
                PUSH(T(tail));
                PUSH(arguments);
                PUSH(lastarg);
                v = H(tail);
                PUSHINT(8);  // continue with this state
                l = 1;
                continue;
            }
            // seperate out the function object and the arguments
            func = H(arguments);
            arguments = T(arguments);            
            // call the function
            if (BUILTIN(func)) // some built-in function
            {
                if (func.basic.value.u == 0) // built-in function 'eval' with special handling
                {
                    if (! PAIR(arguments) ) { printf("'eval' expects 1 argument"); return 1; }
                    v = H(arguments);
                    l = 1;   // evaluate again
                    continue;
                }
                else if (func.basic.value.u == 1) // built-in function 'callcc' with special handling
                {
                    Value cc,qcc,qarg;
                    if (! PAIR(arguments) ) { printf("'call/cc' expects 1 argument"); return 1; }
                    // make continuation descriptor, which will be last argument for the function call
                    v = np(symbol_CONTINUATION, s);
                    // data needed for function evaluation that is immediately done by state 8
                    PUSH(Empty);                 // tail. no more things to add to the argument list
                    PUSH(nl1(H(arguments)));     // arguments preceeding the v
                    PUSH(H(s));                  // lastarg.  just arguments again.
                    l = 8;    // evaluate the function
                    continue;
               }
                else  // 'normal' built-in function
                {
                    v = arguments;
                    if ( (builtintable[func.basic.value.u])() != 0) { return 1; } // error from built-in function 
                    POPINT(l);
                    continue;
                }
            }
            else if ( PAIR(func) && (H(func))==symbol_LAMBDAFUNCTION && PAIR(T(func)) && PAIR(T(T(func))) ) // lambda function
            {
                Value parameters;
                PUSH(environment);       // later, need to switch back to original environment
                PUSHINT(9);
                environment = H(T(func));    // use environment of the function definition
                parameters = H(T(T(func)));  
                while (PAIR(parameters))     // extend environment by parameters
                {
                    if (! PAIR(arguments)) { printf("Too few arguments for function call"); return 1; }
                    environment = np( np( H(parameters), H(arguments) ), environment );
                    parameters = T(parameters);
                    arguments = T(arguments);
                }
                v = T(T(T(func)));
                l = 2;              // evaluate the whole list
                continue;  
            }
            else if ( PAIR(func) && (H(func)==symbol_CONTINUATION) )  // continuation descriptor  
            {            
                Value cont = T(func);
                if (! (EMPTY(cont)) )  // continuation still available 
                {
                    T(func) = Empty;   // only use once
                    s = cont;
                }
                v = PAIR(arguments) ? H(arguments) : Empty;                
                POPINT(l);
                continue;
            }            
            else
            {
                printf("Calling non-procedure"); 
                writevalue(func);
                return(1);       
            }
        }
        case 9:      // intermediate state to switch back to a previous environment
            POP(environment);
            POPINT(l);
            continue;
        default:  // when encountering the prepared return state, finish without error
            return 0;  
        }
    }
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
                if (run_evaluator()!=0) { printf("\n"); return Undefined; }
                defineglobalvalue(p0, v);
                return Undefined;
            }
            else if (PAIR(p0) && onlysymbols(p0))    // define a symbol as a function
            { 
                defineglobalvalue( H(p0), np(symbol_LAMBDAFUNCTION, np(Empty, np(T(p0), T(tail)) )) );
                return Undefined;
            }
        }
        printf("Wrong syntax for 'define'\n");
        return Undefined;
    }
    else 
    {
        v = x;
        if (run_evaluator()!=0) { printf("\n"); return Undefined; }
        else { return v; }
    }
}
