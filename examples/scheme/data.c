#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "data.h"

// global storage accessible from other compilation units
Value stack[10000]; // any stack overflow will crash the machine
Value* stackpointer; // where next pushed value will be placed
Value recycler;     // list of pairs that can already be used
long int pairsallocated;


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


// -- mark-and-sweep collector. using code must call this only if the recycler has rum empty
#define ALLOCATIONSIZE 128
typedef struct PairBlock
{
    struct PairBlock *next;  // internal chaining
    Pair pairs[ALLOCATIONSIZE];   // payload area 
} PairBlock;
PairBlock* firstblock = NULL;

// allocate more pairs and add them to the recycler
void createmorepairs(void)
{
    Pair* p;
    int i;
    PairBlock* block = (PairBlock*) checkedalloc(sizeof(PairBlock));
    block->next = firstblock;
    firstblock = block;

    for (p=block->pairs, i=0; i<ALLOCATIONSIZE; i++, p++)
    {
        p->_0.basic.type = TYPE_EMPTY;
        p->_1.pair = recycler;
        recycler.pair = p;
    }
    pairsallocated += ALLOCATIONSIZE;
}

// mark one pair and all reachable pairs to not be sweeped. can use the stack for temporary storage.
void mark(Value x)
{
    Value* mystack = stackpointer;  // use memory area of stack for my own purposes here
    for (;;)
    {
        if (ANYREFERENCE(x) && (x.pair->_0.basic.type & MARKBIT)==0)  // check if this is an unmarked pair
        {
            // put the tail element on the stack if it is indeed a candidate
            Value t = T(x);
            if (ANYREFERENCE(t) && (t.pair->_0.basic.type & MARKBIT)==0) 
            {
                PUSH(t);
            }
            x.pair->_0.basic.type |= MARKBIT;   // mark the referenced pair
            x = H(x);   // immediately continue with head first
            continue;
        }
        else
        {
            // when having more things on the stack to also check, continue 
            if (stackpointer!=mystack)
            {
                x = POP();
                continue;
            }
            else
            {
                break;
            }
        }                
    }
}

void markandsweep(int writemessage)
{
    PairBlock* block;
    unsigned long int numrecycled;
    unsigned int i;
    
    // mark everything on the stack
    Value* s = stackpointer;
    while (s!=stack)
    {
        s--;
        mark(*s);
    }
    // mark everything stored in global environment
    for (i=0; i<symboltableused; i++)
    {
        mark(symboltable[i].value);
    }

    // traverse all allocated pairs and put everything into the recycler that was not marked.
    // unmark everything else.
    recycler.basic.type=TYPE_EMPTY;
    numrecycled = 0;
    
    for (block=firstblock; block; block=block->next)
    {
        Pair* p;
        for (i=0, p=block->pairs; i<ALLOCATIONSIZE; i++, p++)
        {
            if (p->_0.basic.type & MARKBIT)
            {
                p->_0.basic.type &= ~MARKBIT;  // unmark all marked
            }
            else                               // recycle all others 
            {
                p->_0.basic.type = TYPE_EMPTY;
                p->_1.pair = recycler;
                recycler.pair = p;
                numrecycled++;
            }
        }
    }
    if (writemessage)
    {
        printf("Recycled %ld pairs of %ld total.\n", numrecycled, pairsallocated);
    }
    // when there are too few pairs left after sweeping
    if (numrecycled<100)
    {
        createmorepairs();
    }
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

// create either a 16-bit number or a pair for a 32-bit signed number.
// user code must make sure that there is at least one pair available on the recycler
Value make_number(long int i)
{
    Value v;
    if (i>=0 && i<65536) 
    {
        v.basic.type = TYPE_NUMBER;
        v.basic.value = (unsigned int) i;
    }
    else
    {
        unsigned long int u = (unsigned long int) i;
        Value lo,hi;
        lo.basic.type = TYPE_NUMBER;
        lo.basic.value = (unsigned int) u;
        hi.basic.type = TYPE_NUMBER;
        hi.basic.value = (unsigned int) (u>>16);      
        MAKEPAIR(v, lo, hi);
        v.basic.type |= TYPE_LARGENUMBER;
    }
    return v;
}

long int extract_number(Value v, int* error)
{
    if (NUMBER(v)) 
    {
        return v.basic.value; 
    }
    if (LARGENUMBER(v)) 
    { 
        unsigned long int l = T(v).basic.value;
        l = (l<<16) + H(v).basic.value;
        return (long int) l;
    }
    *error = 1;
    return 0; 
}

void initialize_data(void)
{
    RESETSTACK();
    recycler.basic.type = TYPE_EMPTY;
    pairsallocated = 0;
    createmorepairs(); // start with a reasonable amount of memory
}
