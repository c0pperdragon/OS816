#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "data.h"

// global storage accessible from other compilation units
Value stack[10000]; // any stack overflow will crash the machine
Value* stackpointer; // where next pushed value will be placed
Value recycler;     // list of pairs that can already be used
long int pairsallocated;


void initialize_data(void)
{
    RESETSTACK();
    recycler.basic.type = TYPE_EMPTY;
    pairsallocated = 0;
}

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

unsigned int getsymbol(unsigned char* identifier)
{
    unsigned char* newi;
    unsigned int idx;
    for (idx=0; idx<symboltableused; idx++)
    {
        if (strcmp(identifier, symboltable[idx].identifier)==0) { return idx; }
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
    newi = checkedalloc(strlen(identifier)+1);
    strcpy(newi, identifier);
    idx = symboltableused;
    symboltable[idx].identifier = newi;
    symboltable[idx].value.basic.type = TYPE_UNDEFINED;
    symboltableused++;
    return idx;
}

unsigned char* getidentifier(unsigned int symbolindex)
{
    return symboltable[symbolindex].identifier;
}

// access the global environment
void setglobalvalue(unsigned int symbolindex, Value v)
{
    symboltable[symbolindex].value = v;
}
Value getglobalvalue(unsigned int symbolindex)
{
    return symboltable[symbolindex].value;
}

// non-collecting allocator. simple as can be, but will run out of memory eventually.

#define ALLOCATIONSIZE 128
void providepairs(void)
{
    int i;
    Pair* buffer = (Pair*) checkedalloc(ALLOCATIONSIZE * sizeof(Pair));
    for (i=0; i<ALLOCATIONSIZE; i++)
    {
        buffer->_0.basic.type = TYPE_EMPTY;
        buffer->_1.pair = recycler;
        recycler.pair = buffer;
        buffer++;
    }
    pairsallocated += ALLOCATIONSIZE;
}

// memory management
long int pairs_used()
{
    long int num = pairsallocated;
    Value r = recycler;
    while (PAIR(r))
    {
        num--;
        r = T(r);
    }
    return num;
}

