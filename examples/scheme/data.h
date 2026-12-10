
void initialize_data(void);

// These data structures assume a little-endian system with 16-bit words 

// basic values are tagged with their 16-bit type and contain 16 bit of information  
// which can be either signed or unsigned depending on type
typedef struct 
{
    unsigned int value;
    unsigned int type;     
} BasicValue;

// Values are eighter references of Cells or basic values.
// Distinction is made by looking at the highest bit of of the 
// basic type. If this is cleared, it means it is a reference to a cell.
typedef union 
{
    BasicValue basic;	
    struct Pair* pair;  // lower 24 bits can also be used as pointer 
    long int int30;     // lower 30 bits can also be used as signed number
} Value;

// Pairs (a.k.a "cons cells") have two values inside
typedef struct Pair
{
    Value _0;
    Value _1;
} Pair;

// flag only used during mark&sweep action. all type specifiers must avoid using this bit
#define MARKBIT 0x8000

// Specifies tags for basic types
#define TYPE_UNDEFINED 0x2000
#define TYPE_EMPTY     0x2100
#define TYPE_BOOL      0x2200
#define TYPE_SYMBOL    0x2300
#define TYPE_BUILTIN   0x2400
#define TYPE_NUMBER    0x4000   // lower 14 bits are used in addtion to the 16 value bits

// Tags for reference types (all reference a Pair, but some are not exposed to the scheme language)
#define TYPE_PAIR         0x0000
#define TYPE_CONTINUATION 0x0100
#define TYPE_STRING       0x0200

// convenience type checks
#define UNDEFINED(v) ((v).basic.type==TYPE_UNDEFINED)
#define EMPTY(v) ((v).basic.type==TYPE_EMPTY)
#define BOOL(v) ((v).basic.type==TYPE_BOOL)
#define NUMBER(v) (((v).basic.type & 0x4000)==TYPE_NUMBER)
#define SYMBOL(v) ((v).basic.type==TYPE_SYMBOL)
#define BUILTIN(v) ((v).basic.type==TYPE_BUILTIN)

// pairs that can be accesed by scheme code
#define PAIR(v) (((v).basic.type & 0x7f00)==TYPE_PAIR)
// pair references for special purposes that are opaque for scheme code
#define CONTINUATION(v) (((v).basic.type & 0x7f00)==TYPE_CONTINUATION)
#define STRING(v) (((v).basic.type & 0x7f00)==TYPE_STRING)
// test to see if anything is some reference to a pair
#define ANYREFERENCE(v) (((v).basic.type & 0x7000)==0x0000)

// convenient access methods
#define H(v) ((v).pair->_0)
#define T(v) ((v).pair->_1)

// look up/create a symbol in the global table
unsigned int getsymbol(unsigned char* identifier);
unsigned char* getidentifier(unsigned int symbolindex);

// access the global or local environment
void setglobalvalue(unsigned int symbolindex, Value v);
Value getglobalvalue(unsigned int symbolindex);

// garbage collection to create more pairs to put in recycler
void mark(Value x);
void markandsweep(int writemessage);

// memory management
long int pairs_used(void);

// global storage accessible from other compilation units
extern Value stack[10000]; // any stack overflow will crash the machine
extern Value* stackpointer; // where next pushed value will be placed
extern Value recycler;     // list of pairs that can already be used

// globally available macros to access the data
#define RESETSTACK() (stackpointer=stack)
#define POP() (*(--stackpointer))
#define POPINT() ((*(--stackpointer)).basic.value)
#define PUSH(x) *(stackpointer++)=x
#define PUSHINT(x) (*stackpointer).basic.type=TYPE_NUMBER;(*stackpointer).basic.value=x;stackpointer++
#define MAKEPAIR(p,h,t) p=recycler;recycler=T(recycler);H(p)=h;T(p)=t
#define RECYCLE(p) H(p)=Empty;T(p)=recycler;recycler=p
#define ENSUREPAIR0() if(EMPTY(recycler)){markandsweep(0);}1
#define ENSUREPAIR1(a) if(EMPTY(recycler)){mark(a);markandsweep(0);}1
#define ENSUREPAIR2(a,b) if(EMPTY(recycler)){mark(a);mark(b);markandsweep(0);}1
#define ENSUREPAIR3(a,b,c) if(EMPTY(recycler)){mark(a);mark(b);mark(c);markandsweep(0);}1
#define ENSUREPAIR4(a,b,c,d) if(EMPTY(recycler)){mark(a);mark(b);mark(c);mark(d);markandsweep(0);}1

// support for 30 bit numbers
#define MAKENUMBER(v,li) v.basic.type=TYPE_NUMBER|(((unsigned int)(((unsigned long int)li)>>16))&0x3fff);v.basic.value=(unsigned int)li
#define EXTRACTNUMBER(v) ((v.int30<<2)>>2)
