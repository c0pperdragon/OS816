#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "data.h"

// allocator that just panics when out of memory
void* checkedalloc(int size)
{
    for (;;)
    {
        void* m = malloc(size);
        if (!m) 
        {   
            printf("OUT OF MEMORY!\n");
            exit(0);
        }
        // have blocks crossing bank borders
        {
            unsigned long int start = (unsigned long int) m;
            unsigned long int end = start + (size-1);
            if ((start&0xffff0000) != (end&0xffff0000)) { continue; } // just get a new block
        }        
        return m;
    }
}


// symbol table manager
typedef struct SymbolEntry 
{
    unsigned char *identifier;  // string pointer (never freed)
    Value value;                // value assigned to the symbol in global environment
} SymbolEntry;
SymbolEntry* symboltable = NULL;
unsigned int symboltablelength = 0;
unsigned int symboltableused = 0;

Value getsymbol(unsigned char* identifier)
{
    unsigned int idx=0;
    for (idx=0; idx<symboltableused; idx++)
    {
        if (strcmp(identifier, symboltable[idx].identifier)==0) { goto done; }
    }
    if (symboltableused>=symboltablelength)
    {
        unsigned int newlength = symboltablelength ? symboltablelength*2 : 8;
        SymbolEntry* newtable = checkedalloc(newlength*sizeof(SymbolEntry));
        if (symboltable) 
        {
            memcpy(newtable,symboltable,symboltablelength*sizeof(SymbolEntry));
        }
        symboltable = newtable;
        symboltablelength = newlength;
    }
    {
        unsigned char* newi = checkedalloc(strlen(identifier)+1);
        strcpy(newi, identifier);
        idx = symboltableused;
        symboltable[idx].identifier = newi;
        symboltable[idx].value.basic.type = TYPE_UNDEFINED;
        symboltableused++;
    }
    done:
    { 
        Value v;
        v.basic.type = TYPE_SYMBOL;
        v.basic.value.u = idx;
        return v;
    }
}

unsigned char* getidentifier(Value symbol)
{
    return symboltable[symbol.basic.value.u].identifier;
}


// non-collecting allocator. simple as can be, but will run out of memory eventually.
Pair *pairbufferptr = NULL;
unsigned int pairbufferremaining = 0;
long int pairsallocated = 0;

void allocate_more_pairs(void)
{
    pairbufferremaining = 128;
    pairbufferptr = (Pair*) checkedalloc(128 * sizeof(Pair));
    if (!pairbufferptr) { exit(0); }    
    pairsallocated += 128;
}
Value np(Value _0, Value _1)
{
    Value v;
    if (pairbufferremaining<1) { allocate_more_pairs(); }
    v.pair = pairbufferptr++;
    pairbufferremaining--;
    v.pair->_0 = _0;
    v.pair->_1 = _1;
    return v;
}
Value nl0(void)
{
    Value v;
    v.basic.type = TYPE_EMPTY;
    return v;
}
Value nl1(Value a)
{
    Value v;
    if (pairbufferremaining<1) { allocate_more_pairs(); }
    v.pair = pairbufferptr++;
    pairbufferremaining--;
    v.pair->_0 = a;
    v.pair->_1.basic.type = TYPE_EMPTY;
    return v;    
}
Value nl2(Value a, Value b)
{
    return np(a, nl1(b));
}
Value nb(unsigned int i)
{
    Value r;
    r.basic.type = TYPE_BUILTIN;
    r.basic.value.s = i;
    return r;
}

// memory management
long int pairs_used()
{
    return pairsallocated - pairbufferremaining;
}

// access the global or local environment
void defineglobalvalue(Value symbol, Value v)
{
    unsigned int idx = symbol.basic.value.u;
    symboltable[idx].value = v;
}

Value getvalue(Value symbol, Value environment)
{
    while (PAIR(environment))
    {
        if (symbol == H(H(environment))) 
        {
            return T(H(environment));
        }
        else
        {
            environment = T(environment);
        }
    }
    return symboltable[symbol.basic.value.u].value;
}

int setvalue(Value symbol, Value v, Value environment)
{
    while (PAIR(environment))
    {
        if (symbol == H(H(environment))) 
        {
            T(H(environment)) = v;
            return 0;
        }
        else
        {
            environment = T(environment);
        }
    }
    if (symboltable[symbol.basic.value.u].value.basic.type == TYPE_UNDEFINED) 
    { 
        return 1; 
    }
    symboltable[symbol.basic.value.u].value = v;
    return 0;
}
