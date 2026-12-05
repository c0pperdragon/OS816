#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "evaluate.h"
#include "io.h"

// predefined static values 
Value Empty;
Value Undefined;
Value Number[10];
Value symbol_quote;
Value symbol_LAMBDAFUNCTION;
Value symbol_define;
Value symbol_lambda;
Value symbol_if;
Value symbol_begin;
Value symbol_let;
Value symbol_set;

// enumeration of built-int functions
#define BUILTIN_EVAL 0
#define BUILTIN_CALLCC 1
#define BUILTIN_NULL 2
#define BUILTIN_PAIR 3
#define BUILTIN_CAR 4
#define BUILTIN_CDR 5
#define BUILTIN_CONS 6
#define BUILTIN_LIST 7
#define BUILTIN_APPEND 8
#define BUILTIN_SETCDR 9
#define BUILTIN_PLUS 10
#define BUILTIN_MINUS 11
#define BUILTIN_MUL 12
#define BUILTIN_LESS 13
#define BUILTIN_LESSEQUAL 14
#define BUILTIN_GREATER 15
#define BUILTIN_GREATEREQUAL 16
#define BUILTIN_NOT 17
#define BUILTIN_DISPLAY 18
#define BUILTIN_NEWLINE 19
#define BUILTIN_EXIT 20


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
    symbol_define = getsymbol("define");
    symbol_lambda = getsymbol("lambda");
    symbol_if = getsymbol("if");
    symbol_begin = getsymbol("begin");
    symbol_let = getsymbol("let");
    symbol_set = getsymbol("set!");
    symbol_LAMBDAFUNCTION = getsymbol("\243");
    
    // link up the built-in functions
    defineglobalvalue(getsymbol("eval"), nb(BUILTIN_EVAL));
    defineglobalvalue(getsymbol("call/cc"), nb(BUILTIN_CALLCC));
    defineglobalvalue(getsymbol("call-with-current-continuation"), nb(BUILTIN_CALLCC));
    defineglobalvalue(getsymbol("null?"), nb(BUILTIN_NULL));
    defineglobalvalue(getsymbol("pair?"), nb(BUILTIN_PAIR));
    defineglobalvalue(getsymbol("car"), nb(BUILTIN_CAR));
    defineglobalvalue(getsymbol("cdr"), nb(BUILTIN_CDR));
    defineglobalvalue(getsymbol("cons"), nb(BUILTIN_CONS));
    defineglobalvalue(getsymbol("list"), nb(BUILTIN_LIST));
    defineglobalvalue(getsymbol("append"), nb(BUILTIN_APPEND));
    defineglobalvalue(getsymbol("set-cdr!"), nb(BUILTIN_SETCDR));
    defineglobalvalue(getsymbol("+"), nb(BUILTIN_PLUS));
    defineglobalvalue(getsymbol("-"), nb(BUILTIN_MINUS));
    defineglobalvalue(getsymbol("*"), nb(BUILTIN_MUL));
    defineglobalvalue(getsymbol("<"), nb(BUILTIN_LESS));
    defineglobalvalue(getsymbol("<="), nb(BUILTIN_LESSEQUAL));
    defineglobalvalue(getsymbol(">"), nb(BUILTIN_GREATER));
    defineglobalvalue(getsymbol(">="), nb(BUILTIN_GREATEREQUAL));
    defineglobalvalue(getsymbol("not"), nb(BUILTIN_NOT));
    defineglobalvalue(getsymbol("display"), nb(BUILTIN_DISPLAY));
    defineglobalvalue(getsymbol("newline"), nb(BUILTIN_NEWLINE));
    defineglobalvalue(getsymbol("exit"), nb(BUILTIN_EXIT));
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

Value stack[10000]; // stack overflow will crash the machine

Value evaluate(Value v)
{
#define POP(x) x=*(--s)
#define POPINT(x) x=(*(--s)).basic.value.s
#define PUSH(x) *(s++)=x
#define PUSHINT(x) *(s++)=Number[x]
    Value environment = Empty;  // current variable environment
    Value* s = stack;
    int l = 1; // initial state of the state machine    
    PUSHINT(0);
    for (;;)   // run until hitting the prepared '0' on the stack
    {
      switch(l)          
      { 
        case 1:   // evaluate v and continue according to stack after that
        {
            // symbol look-up, either local or global environments
            if (SYMBOL(v))
            {
                Value r = getvalue(v,environment);
                if (UNDEFINED(r)) { printf("Undefined symbol %s",getidentifier(v)); goto error; }
                v = r;
                POPINT(l);
                continue;               
            }
            // list evaluation
            else if (PAIR(v))
            {                
                Value head = H(v);
                Value tail = T(v);
                // syntax contructs start with a specific well-known symbol
                if (head==symbol_quote) 
                {
                    if (! PAIR(tail)) { printf("Wrong syntax for 'quote'"); goto error; }
                    v = H(tail);
                    POPINT(l); 
                    continue;
                }
                else if (head==symbol_lambda)   // define a lambda function
                {
                    if (!( PAIR(tail) && PAIR(T(tail)) && onlysymbols(H(tail)) )) { printf("Wrong syntax for 'lambda'"); goto error; }
                    v = np(symbol_LAMBDAFUNCTION, np(environment, np(H(tail), T(tail)) ));   
                    POPINT(l);
                    continue;
                } 
                else if (head==symbol_begin)
                {
                    if (! PAIR(tail)) { printf("Wrong syntax for 'begin'"); goto error; }
                    v = tail;
                    l = 2;
                    continue;
                }
                else if (head==symbol_if)    // if-clause
                {                
                    if (! (PAIR(tail) && PAIR(T(tail))) ) { printf("Wrong syntax for 'if'"); goto error; }
                    PUSH(T(tail)); // list containing the true and false branches
                    PUSHINT(4);    // where to continue after evaluating condition
                    v = H(tail);   // the condition needs to be evaluated first
                    l = 1;
                    continue;                    
                }
                else if (head==symbol_set)
                {
                    if (! (PAIR(tail) && SYMBOL(H(tail)) && PAIR(T(tail))) ) { printf("Wrong syntax for 'set!'"); goto error; }
                    PUSH(H(tail));   // the symbol that needs to be set
                    PUSHINT(5);      // where to continue after evaluation
                    v = H(T(tail));
                    l = 1;
                    continue;
                }
                else if (head==symbol_let)
                {
                    Value vardef;
                    if (!( PAIR(tail) && PAIR(T(tail)) && PAIR(H(tail)) )) { printf("Wrong syntax for 'let'"); goto error; }
                    vardef = H(H(tail));
                    if (!( PAIR(vardef) && PAIR(T(vardef)) && SYMBOL(H(vardef)) )) { printf("Wrong syntax for variable declarator in 'let'"); goto error; }                  
                    PUSH(T(tail));      // expressions to be evaluated later with the new bindings
                    PUSH(T(H(tail)));   // list of remaining variable definition blocks, if any
                    PUSH(H(vardef));    // symbol that will be added to environment
                    PUSH(environment);  // the environment (state 6 will not know if it was already extended)
                    PUSHINT(6);         // second half of 'let'                      
                    v = H(T(vardef));   // expression, whose value will be used for the symbol
                    l = 1;
                    continue;
                }
                // normal functions evaluate all parameters before the call                
                PUSHINT(0);        // number of arguments already on the stack
                PUSH(tail);        // tail
                PUSHINT(7);        // second state of general function argument evaluation
                v = head;
                l = 1;
                continue;
            }
            // everything else just evaluates to itself
            else 
            {
                POPINT(l);
                continue;
            }
        }
        case 2:     // evaluate all elements of a list in sequence, the last returns its value
        {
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
        }
        case 3:   // after evaluation of a list item
        {
            POP(v);
            l = 2;
            continue;                
        }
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
                v = H(T(tail));  
                l = 1;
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
            if (setvalue(sym,v,environment)) { printf("Undefined symbol %s", getidentifier(sym)); goto error; }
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
                if (!( PAIR(vardef) && PAIR(T(vardef)) && SYMBOL(H(vardef)) )) { printf("Wrong syntax for variable declarator in 'let'"); goto error; }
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
        case 7:    // second part of general function evaluation
        {
            Value tail,func;
            Value* start;
            int numargs;
            POP(tail);
            POPINT(numargs);
            numargs++;
            PUSH(v);
            // if need to evaluate more arguments
            if (PAIR(tail)) {
                PUSHINT(numargs);
                PUSH(T(tail));
                PUSHINT(7);
                v = H(tail);
                l = 1;
                continue;
            }
            // where the arguments are located on the stack
            start = s - (unsigned int) numargs;
            // seperate out the function object
            func = *start;
            // call the function
            if (BUILTIN(func))  
            {
              // -- any of the many built-in functions. not using subroutines to keep everything compact and fast.
              switch (func.basic.value.u)
              {
                case BUILTIN_EVAL:
                {
                    if (numargs<2) { printf("'eval' expects 1 argument"); goto error; }
                    v = start[1];
                    s = start;
                    l = 1;   // evaluate again
                    continue;
                }
                case BUILTIN_CALLCC:
                {
                    Value calltarget,storedstack;
                    int i;
                    if (numargs<2) { printf("'call/cc' expects 1 argument"); goto error; }
                    calltarget = start[1];    // what to call
                    s = start;                    
                    // transform the current stack to a scheme list for later use (clearing the stack in the process)
                    storedstack = Empty;
                    for (i=s-stack; i>0; i--) 
                    {
                        Value e;
                        POP(e);
                        storedstack = np(e, storedstack);
                    }
                    // make continuation descriptor, which will also be last argument for the function call
                    v = np(storedstack,environment);
                    v.basic.type |= PROTECTIONBIT;
                    // add state to the stack for calling the continuation
                    PUSH(v);
                    PUSHINT(i);
                    // data needed for function evaluation that is immediately done by state 7
                    PUSH(calltarget);       // function to be called
                    PUSHINT(1);             // the function is currently the only argument on the stack
                    PUSH(Empty);            // tail. no more things to add to the argument list
                    l = 7;     // evaluate the function
                    continue;
                }
                case BUILTIN_NULL:
                {
                    if (numargs<2) { printf("Need argument for 'null?'"); goto error; }
                    v.basic.value.u = EMPTY(start[1]) ? 1 : 0;
                    v.basic.type = TYPE_BOOL;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_PAIR:
                {
                    if (numargs<2) { printf("Need argument for 'pair?'"); goto error; }
                    v.basic.value.u = PAIR(start[1]) ? 1 : 0;
                    v.basic.type = TYPE_BOOL;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_CAR:
                {
                    if (numargs<2) { printf("Need argument for 'car'"); goto error; }
                    if (!PAIR(start[1])) { printf("Argument for 'car' must be a pair"); goto error; }
                    v = H(start[1]);
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_CDR:
                {
                    if (numargs<2) { printf("Need argument for 'cdr'"); goto error; }
                    if (!PAIR(start[1])) { printf("Argument for 'cdr' must be a pair"); goto error; }
                    v = T(start[1]);
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_CONS:
                {
                    if (numargs<3) { printf("Need 2 arguments for 'cons'"); goto error; }
                    v = np(start[1], start[2]);
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_LIST:
                {
                    int i;
                    v = Empty;
                    for (i=numargs-1; i>=1; i--)
                    {
                        v = np(start[i],v);
                    }
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_APPEND:
                {
                    if (numargs<2) 
                    {
                        v = Empty;
                    }
                    else if (numargs<3)
                    {
                        v = start[1];
                    }
                    else
                    {   
                        Value head = Empty;
                        Value last = Empty;
                        int i;
                        for (i=1; i<numargs-1; i++)
                        {
                            Value p = start[i];
                            while (PAIR(p)) 
                            {
                                if (EMPTY(head)) 
                                {
                                    head = np(H(p), Empty);
                                    last = head;
                                }
                                else
                                {
                                    T(last) = np(H(p),Empty);
                                    last = T(last);
                                }
                                p = T(p);
                            }
                        }
                        if (EMPTY(head)) 
                        {
                            v = start[numargs-1];
                        }
                        else
                        {
                            T(last) = start[numargs-1];
                            v = head;
                        }
                    }
                    s = start;
                    POPINT(l);
                    continue;                    
                }
                case BUILTIN_SETCDR:
                {
                    if (numargs<3) { printf("Need 2 arguments for 'set-cdr!'"); goto error; }
                    if (!PAIR(start[1])) { printf("First argument for 'set-cdr!' must be a pair"); goto error; }
                    T(start[1]) = start[2];
                    v = Empty;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_PLUS:
                {
                    int i;
                    v.basic.type = TYPE_NUMBER;
                    v.basic.value.s = 0;
                    for (i=1; i<numargs; i++)
                    {
                        if (!NUMBER(start[i])) { printf("Number expected for '+'"); goto error; }
                        v.basic.value.s += start[i].basic.value.s;
                    }
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_MINUS:
                {
                    int i;
                    int foundone = 0;
                    v.basic.type = TYPE_NUMBER;
                    v.basic.value.s = 0;
                    for (i=1; i<numargs; i++)
                    {
                        if (!NUMBER(start[i])) { printf("Number expected for '-'"); goto error; }
                        if (!foundone) { v.basic.value.s = start[i].basic.value.s; }
                        else { v.basic.value.s -= start[i].basic.value.s; }
                        foundone = 1;
                    }
                    if (!foundone) { printf("At least one argument expected for '-'"); goto error; }        
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_MUL:
                {
                    int i;
                    v.basic.type = TYPE_NUMBER;
                    v.basic.value.s = 1;
                    for (i=1; i<numargs; i++)
                    {
                        if (!NUMBER(start[i])) { printf("Number expected for '*'"); goto error; }
                        v.basic.value.s *= start[i].basic.value.s;
                    }
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_LESS:
                {
                    if (numargs<3) { printf("Need 2 arguments for '<'"); goto error; }
                    if (!NUMBER(start[1]) || !NUMBER(start[2])) { printf("Need numbers for '<'"); goto error; }
                    v.basic.type = TYPE_BOOL;
                    v.basic.value.u = (start[1].basic.value.s < start[2].basic.value.s) ? 1 : 0;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_LESSEQUAL:
                {
                    if (numargs<3) { printf("Need 2 arguments for '<='"); goto error; }
                    if (!NUMBER(start[1]) || !NUMBER(start[2])) { printf("Need numbers for '<='"); goto error; }
                    v.basic.type = TYPE_BOOL;
                    v.basic.value.u = (start[1].basic.value.s <= start[2].basic.value.s) ? 1 : 0;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_GREATER:
                {
                    if (numargs<3) { printf("Need 2 arguments for '>'"); goto error; }
                    if (!NUMBER(start[1]) || !NUMBER(start[2])) { printf("Need numbers for '>'"); goto error; }
                    v.basic.type = TYPE_BOOL;
                    v.basic.value.u = (start[1].basic.value.s > start[2].basic.value.s) ? 1 : 0;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_GREATEREQUAL:
                {
                    if (numargs<3) { printf("Need 2 arguments for '>='"); goto error; }
                    if (!NUMBER(start[1]) || !NUMBER(start[2])) { printf("Need numbers for '>='"); goto error; }
                    v.basic.type = TYPE_BOOL;
                    v.basic.value.u = (start[1].basic.value.s >= start[2].basic.value.s) ? 1 : 0;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_NOT:
                {
                    if (numargs<2) { printf("Need argument for 'not'"); goto error; }
                    v.basic.type = TYPE_BOOL;
                    v.basic.value.u = (BOOL(start[1]) && start[1].basic.value.u==0) ? 1 : 0;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_DISPLAY:
                {
                    if (numargs<2) { printf("Need argument for 'display'"); goto error; }   
                    writevalue(start[1]);
                    v = Empty;
                    s = start;
                    POPINT(l);
                    continue;
                }
                case BUILTIN_NEWLINE:
                {
                    printf("\n");
                    v = Empty;
                    s = start;
                    POPINT(l);
                    continue;
                }
               case BUILTIN_EXIT:
                {
                    exit(0);
                    v = Empty;
                    s = start;
                    POPINT(l);
                    continue;
                }
                default: 
                {
                    printf("Unknown built-in function %d", func.basic.value.u); goto error; 
                }
              }
            }
            // -- calling lambda function
            else if ( PAIR(func) && (H(func))==symbol_LAMBDAFUNCTION && PAIR(T(func)) && PAIR(T(T(func))) ) 
            {
                int i = 1;
                Value originalenvironment = environment;
                Value parameters = H(T(T(func)));
                environment = H(T(func));   // use environment of the function definition
                while (PAIR(parameters))     // extend environment by parameters
                {
                    if (i>=numargs) { printf("Too few arguments for function call"); goto error; }
                    environment = np( np(H(parameters), start[i]), environment );
                    parameters = T(parameters);
                    i=i+1;
                }
                v = T(T(T(func)));
                s = start;
                PUSH(originalenvironment);  // later, need to switch back to original environment
                PUSHINT(9);
                l = 2;                // evaluate the whole list
                continue;  
            }
            // -- calling continuation descriptor  
            else if ( PROTECTEDPAIR(func) )  
            {            
                Value storedstack = H(func);
                environment = T(func);
                if (EMPTY(storedstack)) { printf("Continuation can only be activated once"); goto error; }
                H(func) = Empty;
                s = stack; // restore stack from stored data
                v = numargs>=2 ? start[1] : Empty;                
                while (! (EMPTY(storedstack)))
                {
                    PUSH(H(storedstack));
                    storedstack = T(storedstack);
                }
                POPINT(l);
                continue;
            }            
            else
            {
                printf("Calling non-procedure "); 
                writevalue(func);
                goto error;       
            }
        }
        case 8:   // state on bottom of stack to activate a continuation
        {
            Value cont;
            Value storedstack;
            POP(cont);
            storedstack = H(cont);
            if (EMPTY(storedstack)) { printf("Continuation can only be activated once"); goto error; }
            H(cont) = Empty;
            s=stack;      // restore stack from stored data
            while (! (EMPTY(storedstack) )) 
            {
                PUSH(H(storedstack));
                storedstack = T(storedstack);
            }
            POPINT(l);
            continue;          
        }            
        case 9:      // intermediate state to switch back to a previous environment
        {
            POP(environment);
            POPINT(l);
            continue;
        }
        default:  // when encountering the prepared return state, finish evaluation
        {
            return v;  
        }
      }
    }
  error:
    printf("\n");
    return Undefined;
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
                Value r = evaluate(H(T(tail)));
                if (!UNDEFINED(r)) 
                { 
                    defineglobalvalue(p0, r);
                }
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
        return evaluate(x);
    }
}
