#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "evaluate.h"
#include "io.h"

// predefine symbols
unsigned int symbol_quote;
unsigned int symbol_LAMBDAFUNCTION;
unsigned int symbol_define;
unsigned int symbol_lambda;
unsigned int symbol_if;
unsigned int symbol_begin;
unsigned int symbol_let;
unsigned int symbol_set;

// predefined static values 
Value Empty;
Value Undefined;
Value Lambdafunction;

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
#define BUILTIN_GC 21

void addbuiltinfunction(unsigned char* identifier, unsigned int code)
{
    Value b;
    b.basic.type = TYPE_BUILTIN;
    b.basic.value = code;
    setglobalvalue(getsymbol(identifier), b);
}

void initialize_evaluator(void)
{
    // well-known symbols
    symbol_quote = getsymbol("quote");
    symbol_LAMBDAFUNCTION = getsymbol("\243");
    symbol_define = getsymbol("define");
    symbol_lambda = getsymbol("lambda");
    symbol_if = getsymbol("if");
    symbol_begin = getsymbol("begin");
    symbol_let = getsymbol("let");
    symbol_set = getsymbol("set!");
    
    // predefined constants
    Undefined.basic.type = TYPE_UNDEFINED;
    Empty.basic.type = TYPE_EMPTY;    
    Lambdafunction.basic.type = TYPE_SYMBOL;
    Lambdafunction.basic.value = symbol_LAMBDAFUNCTION;
    
    // link up the built-in functions
    addbuiltinfunction("eval", BUILTIN_EVAL);
    addbuiltinfunction("call/cc", BUILTIN_CALLCC);
    addbuiltinfunction("call-with-current-continuation", BUILTIN_CALLCC);
    addbuiltinfunction("null?", BUILTIN_NULL);
    addbuiltinfunction("pair?", BUILTIN_PAIR);
    addbuiltinfunction("car", BUILTIN_CAR);
    addbuiltinfunction("cdr", BUILTIN_CDR);
    addbuiltinfunction("cons", BUILTIN_CONS);
    addbuiltinfunction("list", BUILTIN_LIST);
    addbuiltinfunction("append", BUILTIN_APPEND);
    addbuiltinfunction("set-cdr!", BUILTIN_SETCDR);
    addbuiltinfunction("+", BUILTIN_PLUS);
    addbuiltinfunction("-", BUILTIN_MINUS);
    addbuiltinfunction("*", BUILTIN_MUL);
    addbuiltinfunction("<", BUILTIN_LESS);
    addbuiltinfunction("<=", BUILTIN_LESSEQUAL);
    addbuiltinfunction(">", BUILTIN_GREATER);
    addbuiltinfunction(">=", BUILTIN_GREATEREQUAL);
    addbuiltinfunction("not", BUILTIN_NOT);
    addbuiltinfunction("display", BUILTIN_DISPLAY);
    addbuiltinfunction("newline", BUILTIN_NEWLINE);
    addbuiltinfunction("exit", BUILTIN_EXIT);
    addbuiltinfunction("gc", BUILTIN_GC);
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


// Structure of the environment:
// ( ( symbol . value ) . parent-environment )
// When a new variable is created (with "let" or for the parameters at a function call), a new environment is
// created that links to its parent environment (which can be Empty).
// When a variable is accessed, a search is made through the chain of environments. If nothing can be found, the
// global environment is used. If the symbols is not there either, an error is thrown.
// To allow reuse of pairs, there are situations, where the environment can be quickly recycled after a function
// call terminates. This is the case for all environments in which no lambda expression was created (as these
// would be able to access the environment after the original function terminated). To keep track of those
// "leaked" environments, the environment structure is modified, so the symbol is then additonally enclosed by a 
// pair, like so:
// ( ( (symbol) . value ) .parent-environment )


Value evaluate(Value v)
{
    Value environment = Empty;  // current variable environment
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
                Value ev;
                unsigned int symidx = v.basic.value;
                // search through environments
                for (ev=environment; PAIR(ev); ev=T(ev)) 
                {
                    Value binding = H(ev);  // must be referencing a pair
                    Value head = H(binding);  // can be either a symbol already, or a list containg a symbol
                    if (SYMBOL(head))
                    {   
                        if (head.basic.value == symidx) { v = T(binding); goto symbolfound; }
                    }
                    else
                    {
                        if (H(head).basic.value == symidx) { v = T(binding); goto symbolfound; }    
                    }
                }
                v = getglobalvalue(symidx);
                if (UNDEFINED(v)) { printf("Undefined symbol %s",getidentifier(symidx)); goto error; }
              symbolfound:
                l=POPINT();
                continue;               
            }
            // list evaluation
            else if (PAIR(v))
            {                
                Value head = H(v);
                Value tail = T(v);
                // syntax contructs start with a specific well-known symbol
                if (SYMBOL(head)) 
                {
                    if (head.basic.value==symbol_quote) 
                    {
                        if (! PAIR(tail)) { printf("Wrong syntax for 'quote'"); goto error; }
                        v = H(tail);
                        l=POPINT(); 
                        continue;
                    }
                    else if (head.basic.value==symbol_lambda)   // define a lambda function
                    {
                        Value e;
                        if (!( PAIR(tail) && PAIR(T(tail)) && onlysymbols(H(tail)) )) { printf("Wrong syntax for 'lambda'"); goto error; }
                        // when a lambda is created on this enviroment, the environment (and all parents) can no longer be recycled
                        for (e=environment; !EMPTY(e); e=T(e))
                        {
                            Value binding = H(e);
                            if (PAIR(H(binding))) { break; } // when already marked as non-recycleable, the parents are already marked also
                            else 
                            {
                                Value markedsymbol;
                                ENSUREPAIR4(environment,tail,e,binding);
                                MAKEPAIR(markedsymbol,H(binding),Empty);
                                H(binding) = markedsymbol;
                            }
                        }
                        ENSUREPAIR2(environment,tail);
                        MAKEPAIR(e, environment, tail);
                        ENSUREPAIR2(environment,e);
                        MAKEPAIR(v, Lambdafunction, e);   
                        l=POPINT();
                        continue;
                    } 
                    else if (head.basic.value==symbol_begin)
                    {
                        if (! PAIR(tail)) { printf("Wrong syntax for 'begin'"); goto error; }
                        v = tail;
                        l = 2;
                        continue;
                    }
                    else if (head.basic.value==symbol_if)    // if-clause
                    {                
                        if (! (PAIR(tail) && PAIR(T(tail))) ) { printf("Wrong syntax for 'if'"); goto error; }
                        PUSH(T(tail)); // list containing the true and false branches
                        PUSHINT(4);    // where to continue after evaluating condition
                        v = H(tail);   // the condition needs to be evaluated first
                        l = 1;
                        continue;                    
                    }
                    else if (head.basic.value==symbol_set)
                    {
                        if (! (PAIR(tail) && SYMBOL(H(tail)) && PAIR(T(tail))) ) { printf("Wrong syntax for 'set!'"); goto error; }
                        PUSH(H(tail));   // the symbol that needs to be set
                        PUSHINT(5);      // where to continue after evaluation
                        v = H(T(tail));
                        l = 1;
                        continue;
                    }
                    else if (head.basic.value==symbol_let)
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
                l=POPINT();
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
            v=POP();
            l = 2;
            continue;                
        }
        case 4:   // second part of if
        {
            Value tail = POP();    
            if (!( BOOL(v) && (v.basic.value==0) ))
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
                l=POPINT();
                continue;
            }
        }
        case 5:   // second part of set!
        {
            Value ev;
            unsigned int symidx = POP().basic.value;
            // search through environments
            for (ev = environment; PAIR(ev); ev=T(ev))
            {
                Value binding = H(ev);  // must be referencing a pair
                Value head = H(binding);  // can be either a symbol already, or a list containg a symbol
                if (SYMBOL(head))
                {   
                    if (head.basic.value == symidx) { T(binding) = v; goto setsymbolfound; }
                }
                else
                {
                    if (H(head).basic.value == symidx) { T(binding) = v; goto setsymbolfound; }    
                }
            }
            if (UNDEFINED(getglobalvalue(symidx))) { printf("Undefined symbol %s",getidentifier(symidx)); goto error; }
            setglobalvalue(symidx,v);
          setsymbolfound:   
            v = Empty;
            l=POPINT();
            continue;
        }
        case 6:   // second part of let
        {
            Value newenvironment = POP();// possibly already extended environment
            Value sym = POP();           // the symbol that is set
            Value varlist = POP();       // list of the remaining variable definition blocks 
                                     // list of expressions to be evaluated remains on the stack  
            Value p,binding;
            ENSUREPAIR4(newenvironment,varlist,sym,v);            
            MAKEPAIR(binding, sym,v);           // extend the new environment
            ENSUREPAIR3(newenvironment,varlist,binding);            
            MAKEPAIR(p, binding, newenvironment);            
            newenvironment = p;                   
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
                v = POP();     // list of expressions to be evaluated is finally taken from stack
                PUSH(environment); // insert intermediate state to restore environment later
                PUSHINT(9);
                environment = newenvironment;
                l = 2;
                continue;
            }
        }
        case 7:    // second part of general function evaluation
        {
            Value func;
            Value* start;
            Value tail = POP();
            int numargs = POPINT() + 1;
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
            start = stackpointer - (unsigned int) numargs;
            // seperate out the function object (no need for extra protection against gargabe collection)
            func = *start;
            // -- calling a built-in function
            if (BUILTIN(func))  
            {
                // -- any of the many built-in functions. not using subroutines to keep everything compact and fast.
                switch (func.basic.value)
                {
                    case BUILTIN_EVAL:
                    {
                        if (numargs<2) { printf("'eval' expects 1 argument"); goto error; }
                        v = start[1];
                        stackpointer = start;
                        l = 1;   // evaluate again
                        continue;
                    }
                    case BUILTIN_CALLCC:
                    {
                        Value calltarget,storedstack;
                        int i;
                        if (numargs<2) { printf("'call/cc' expects 1 argument"); goto error; }
                        calltarget = start[1];    // what to call
                        stackpointer = start;                    
                        // transform the current stack to a scheme list for later use (clearing the stack in the process)
                        storedstack = Empty;
                        for (i=stackpointer-stack; i>0; i--) 
                        {
                            Value e = POP();
                            Value s2;
                            ENSUREPAIR4(environment,calltarget,storedstack,e);
                            MAKEPAIR(s2,e,storedstack);
                            storedstack = s2;
                        }
                        // make continuation descriptor, which will also be last argument for the function call
                        ENSUREPAIR3(environment,calltarget,storedstack);
                        MAKEPAIR(v,storedstack,environment);
                        v.basic.type |= TYPE_CONTINUATION;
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
                        v.basic.value = EMPTY(start[1]) ? 1 : 0;
                        v.basic.type = TYPE_BOOL;
                        break;
                    }
                    case BUILTIN_PAIR:
                    {
                        if (numargs<2) { printf("Need argument for 'pair?'"); goto error; }
                        v.basic.value = PAIR(start[1]) ? 1 : 0;
                        v.basic.type = TYPE_BOOL;
                        break;
                    }
                    case BUILTIN_CAR:
                    {
                        if (numargs<2) { printf("Need argument for 'car'"); goto error; }
                        if (!PAIR(start[1])) { printf("Argument for 'car' must be a pair"); goto error; }
                        v = H(start[1]);
                        break;
                    }
                    case BUILTIN_CDR:
                    {
                        if (numargs<2) { printf("Need argument for 'cdr'"); goto error; }
                        if (!PAIR(start[1])) { printf("Argument for 'cdr' must be a pair"); goto error; }
                        v = T(start[1]);
                        break;
                    }
                    case BUILTIN_CONS:
                    {
                        if (numargs<3) { printf("Need 2 arguments for 'cons'"); goto error; }
                        ENSUREPAIR1(environment);
                        MAKEPAIR(v, start[1], start[2]);
                        break;
                    }
                    case BUILTIN_LIST:
                    {
                        int i;
                        v = Empty;
                        for (i=numargs-1; i>=1; i--)
                        {
                            Value p;
                            ENSUREPAIR2(environment,v);
                            MAKEPAIR(p, start[i],v);
                            v = p;
                        }
                        break;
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
                                    ENSUREPAIR2(environment,head);
                                    if (EMPTY(head)) 
                                    {
                                        MAKEPAIR(head, H(p), Empty);
                                        last = head;
                                    }
                                    else
                                    {
                                        Value q;
                                        MAKEPAIR(q, H(p), Empty);
                                        T(last) = q;
                                        last = q;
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
                        break;
                    }
                    case BUILTIN_SETCDR:
                    {
                        if (numargs<3) { printf("Need 2 arguments for 'set-cdr!'"); goto error; }
                        if (!PAIR(start[1])) { printf("First argument for 'set-cdr!' must be a pair"); goto error; }
                        T(start[1]) = start[2];
                        v = Empty;
                        break;
                    }
                    case BUILTIN_PLUS:
                    {
                        int i,err=0;
                        long int sum = 0;
                        for (i=1; i<numargs; i++)
                        {
                            sum += extract_number(start[i],&err);
                        }
                        if (err) { printf("Number expected for '+'"); goto error; }
                        ENSUREPAIR1(environment);
                        v = make_number(sum);
                        break;
                    }
                    case BUILTIN_MINUS:
                    {
                        int i,err=0;
                        long int sum = 0;
                        if (numargs<2) { printf("At least one argument expected for '-'"); goto error; }
                        sum = extract_number(start[1],&err);
                        for (i=2; i<numargs; i++) 
                        { 
                            sum -= extract_number(start[i],&err); 
                        }    
                        if (err) { printf("Number expected for '-'"); goto error; }                        
                        ENSUREPAIR1(environment);
                        v = make_number(sum);
                        break;
                    }
                    case BUILTIN_MUL:
                    {
                        int i,err=0;
                        long int prod = 1;
                        for (i=1; i<numargs; i++)
                        {
                            prod *= extract_number(start[i],&err);
                        }
                        if (err) { printf("Number expected for '*'"); goto error; }                        
                        ENSUREPAIR1(environment);
                        v = make_number(prod);
                        break;
                    }
                    case BUILTIN_LESS:
                    {
                        int err=0;
                        if (numargs<3) { printf("Need 2 arguments for '<'"); goto error; }
                        v.basic.type = TYPE_BOOL;
                        v.basic.value = (extract_number(start[1],&err) < extract_number(start[2],&err)) ? 1 : 0;
                        if (err) { printf("Need numbers for '<'"); goto error; }
                        break;
                    }
                    case BUILTIN_LESSEQUAL:
                    {
                        int err=0;
                        if (numargs<3) { printf("Need 2 arguments for '<='"); goto error; }
                        v.basic.type = TYPE_BOOL;
                        v.basic.value = (extract_number(start[1],&err) <= extract_number(start[2],&err)) ? 1 : 0;
                        if (err) { printf("Need numbers for '<='"); goto error; }
                        break;
                    }
                    case BUILTIN_GREATER:
                    {
                        int err=0;
                        if (numargs<3) { printf("Need 2 arguments for '>'"); goto error; }
                        v.basic.type = TYPE_BOOL;
                        v.basic.value = (extract_number(start[1],&err) > extract_number(start[2],&err)) ? 1 : 0;
                        if (err) { printf("Need numbers for '>'"); goto error; }
                        break;
                    }
                    case BUILTIN_GREATEREQUAL:
                    {
                        int err=0;
                        if (numargs<3) { printf("Need 2 arguments for '>='"); goto error; }
                        v.basic.type = TYPE_BOOL;
                        v.basic.value = (extract_number(start[1],&err) >= extract_number(start[2],&err)) ? 1 : 0;
                        if (err) { printf("Need numbers for '>='"); goto error; }
                        break;
                    }
                    case BUILTIN_NOT:
                    {
                        if (numargs<2) { printf("Need argument for 'not'"); goto error; }
                        v.basic.type = TYPE_BOOL;
                        v.basic.value = (BOOL(start[1]) && start[1].basic.value==0) ? 1 : 0;
                        break;
                    }
                    case BUILTIN_DISPLAY:
                    {
                        if (numargs<2) { printf("Need argument for 'display'"); goto error; }   
                        writevalue(start[1]);
                        v = Empty;
                        break;
                    }
                    case BUILTIN_NEWLINE:
                    {
                        printf("\n");
                        v = Empty;
                        break;
                    }
                    case BUILTIN_EXIT:
                    {
                        exit(0);
                        v = Empty;
                        break;
                    }
                    case BUILTIN_GC:
                    {                
                        mark(environment);
                        markandsweep(1);
                        v = Empty;
                        break;
                    }
                    default: 
                    {
                        printf("Unknown built-in function %d", func.basic.value); goto error; 
                    }
                }              
                // after any of the "regular" functions does its "break" after finish, do some cleanup
                stackpointer = start;
                l = POPINT();
                continue;
            }
            // -- calling lambda function
            else if ( PAIR(func) && SYMBOL(H(func)) && H(func).basic.value==symbol_LAMBDAFUNCTION && PAIR(T(func)) && PAIR(T(T(func))) ) 
            {
                int i = 1;
                Value originalenvironment = environment;
                Value parameters = H(T(T(func)));
                environment = H(T(func));   // use environment of the function definition
                while (PAIR(parameters))     // extend environment by parameters
                {
                    Value binding;
                    Value node;
                    if (i>=numargs) { printf("Too few arguments for function call"); goto error; }
                    ENSUREPAIR2(environment,originalenvironment);
                    MAKEPAIR(binding, H(parameters), start[i]);   
                    ENSUREPAIR3(environment,originalenvironment,binding);
                    MAKEPAIR(node, binding, environment);
                    environment = node;
                    parameters = T(parameters);
                    i=i+1;
                }
                v = T(T(T(func)));
                stackpointer = start;
                if (NUMBER(stackpointer[-1]) && (stackpointer[-1].basic.value == 9))  // when there is already an environment reset on the stack, there is no point adding another one
                {   // immediately recycle the environments which will no longer be used
                    Value target=stackpointer[-2];
                    while (originalenvironment!=target)   // originalenvironment can be used freely, as it is no longer used afterwards
                    {
                        Value binding = H(originalenvironment);
                        Value tail = T(originalenvironment);
                        if (PAIR(H(binding))) // this signifies that the binding may have leaked and must not be recycled
                        { 
                            break; 
                        }
                        RECYCLE(binding);
                        RECYCLE(originalenvironment);
                        originalenvironment = tail;
                    }
                }
                else    // if no environment reset already on the stack yet, add one 
                {
                    PUSH(originalenvironment);  // later, need to switch back to original environment
                    PUSHINT(9);
                }
                l = 2;                // evaluate the whole list
                continue;  
            }
            // -- calling continuation descriptor  
            else if ( CONTINUATION(func) )  
            {            
                Value storedstack = H(func);
                environment = T(func);
                if (EMPTY(storedstack)) { printf("Continuation can only be activated once"); goto error; }
                H(func) = Empty;
                stackpointer = stack; // restore stack from stored data, which can then be recycled
                v = numargs>=2 ? start[1] : Empty;                
                while (! (EMPTY(storedstack)))
                {
                    Value p = storedstack;
                    PUSH(H(storedstack));
                    storedstack = T(storedstack);
                    RECYCLE(p);
                }
                l=POPINT();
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
            cont = POP();
            storedstack = H(cont);
            if (EMPTY(storedstack)) { printf("Continuation can only be activated once"); goto error; }
            H(cont) = Empty;
            stackpointer = stack;      // restore stack from stored data, which can then be recycled
            while (! (EMPTY(storedstack) )) 
            {
                Value p = storedstack;
                PUSH(H(storedstack));
                storedstack = T(storedstack);
                RECYCLE(p);
            }
            l=POPINT();
            continue;          
        }            
        case 9:      // intermediate state to switch back to a previous environment
        {
            Value target=POP();
            // roll back environment and recycle pairs
            while (environment!=target)
            {
                Value binding = H(environment);
                Value tail = T(environment);
                if (PAIR(H(binding))) // this signifies that the binding may have leaked and must not be recycled
                { 
                    environment = target;  // stop recycling and go straight to target
                    break; 
                }
                RECYCLE(binding);
                RECYCLE(environment);
                environment = tail;
            }
            l=POPINT();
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
    if (PAIR(x) && SYMBOL(H(x)) && (H(x).basic.value==symbol_define))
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
                    setglobalvalue(p0.basic.value, r);
                }
                return Undefined;
            }
            else if (PAIR(p0) && onlysymbols(p0))    // define a symbol as a function
            { 
                Value l0,l1,l2;
                unsigned int symindex = H(p0).basic.value;
                ENSUREPAIR2(tail,p0);
                MAKEPAIR(l2, T(p0), T(tail));   
                ENSUREPAIR1(l2);
                MAKEPAIR(l1, Empty, l2);
                ENSUREPAIR1(l1);
                MAKEPAIR(l0, Lambdafunction, l1);
                setglobalvalue(symindex, l0);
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
