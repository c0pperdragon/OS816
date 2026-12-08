
void initialize_data(void);

// These data structures assume a little-endian system with 16-bit words 

// basic values are tagged with their 16-bit type and contain 16 bit of information  
// which can be either signed or unsigned depending on type
typedef struct 
{
    union {
        unsigned int u;
        int s;
    } value;
    unsigned int type;     
} BasicValue;

// Values are eighter references of Cells or basic values.
// Distinction is made by looking at the highest bit of of the 
// basic type. If this is cleared, it means it is a reference to a cell.
typedef union 
{
    BasicValue basic;	
    struct Pair* pair;
} Value;

// Pairs (a.k.a "cons cells") have two values inside
typedef struct Pair
{
    Value _0;
    Value _1;
} Pair;

// Specifies tags for basic types (everything with no high bit is a Pair reference)
#define TYPE_UNDEFINED 0x8000
#define TYPE_EMPTY     0x8100
#define TYPE_BOOL      0x8200
#define TYPE_NUMBER    0x8300
#define TYPE_SYMBOL    0x8400
#define TYPE_BUILTIN   0x8500

// convenience type checks
#define UNDEFINED(v) ((v).basic.type==TYPE_UNDEFINED)
#define EMPTY(v) ((v).basic.type==TYPE_EMPTY)
#define BOOL(v) ((v).basic.type==TYPE_BOOL)
#define NUMBER(v) ((v).basic.type==TYPE_NUMBER)
#define SYMBOL(v) ((v).basic.type==TYPE_SYMBOL)
#define BUILTIN(v) ((v).basic.type==TYPE_BUILTIN)

// pairs that can be accesed by scheme code
#define PAIR(v) (((v).basic.type & 0xF000)==0)
// pair references for special purposes that are opaque for scheme code
#define PROTECTIONBIT 0x4000
#define PROTECTEDPAIR(v) (((v).basic.type & 0xF000)==PROTECTIONBIT)

// convenient access methods
#define H(v) ((v).pair->_0)
#define T(v) ((v).pair->_1)

// look up/create a symbol in the global table
unsigned int getsymbol(unsigned char* identifier);
unsigned char* getidentifier(unsigned int symbolindex);

// access the global or local environment
void setglobalvalue(unsigned int symbolindex, Value v);
Value getglobalvalue(unsigned int symbolindex);

// create more pairs to put in recycler
void providepairs(void);

// memory management
long int pairs_used(void);


// global storage accessible from other compilation units
extern Value stack[10000]; // any stack overflow will crash the machine
extern Value* stackpointer; // where next pushed value will be placed
extern Value recycler;     // list of pairs that can already be used

// globally available macros to access the data
#define RESETSTACK() (stackpointer=stack)
#define POP() (*(--stackpointer))
#define POPINT() ((*(--stackpointer)).basic.value.s)
#define PUSH(x) *(stackpointer++)=x
#define PUSHINT(x) (*stackpointer).basic.type=TYPE_NUMBER;(*stackpointer).basic.value.s=x;stackpointer++
#define ENSUREPAIR() if(EMPTY(recycler))providepairs()
#define ENSURE2PAIRS() if(EMPTY(recycler)||EMPTY(T(recycler)))providepairs()
#define ENSURE3PAIRS() if(EMPTY(recycler)||EMPTY(T(recycler))||EMPTY(T(T(recycler))))providepairs()
#define MAKEPAIR(p,h,t) p=recycler;recycler=T(recycler);H(p)=h;T(p)=t
#define RECYCLE(p) H(p)=Empty;T(p)=recycler;recycler=p
