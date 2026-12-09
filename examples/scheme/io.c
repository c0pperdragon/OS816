#include <stdio.h>
#include <string.h>
#include "data.h"
#include "io.h"

unsigned char buffer[80];
unsigned int cursor;

void receiveline(unsigned char* prompt, int onlyifempty)
{
    unsigned int i;
    unsigned int maxlen = 79 - strlen(prompt);
    unsigned int len = 0;
    
    if (onlyifempty && buffer[cursor]) { return; }
    
    cursor = 0;
    buffer[0] = '\0';
    printf ("%s",prompt);
    for (;;)
    {
        unsigned int c = getchar();
        if (c>=32 && c<127 && len<maxlen)
        {
            buffer[len] = (char) c;
            len++;
            buffer[len] = '\0';
            putchar(c);
        }
        else if (c=='\n' || c=='\r')
        {            
            putchar('\n');            
            break; 
        }
        else if (c=='\b' && len>0)
        {
            if (buffer[0]!=':') 
            { 
                printf("\b\033[0K");
            }
            len--;
            buffer[len] = '\0';
        }
    }
    // cut string short when containing a comment
    for (i=0; i<len; i++) 
    {
        if (buffer[i]==';') 
        {
            buffer[i] = '\0';
            return;
        }
    }
}

unsigned long int parsepositive(unsigned char* txt, unsigned int len)
{
    unsigned long int v = 0;
    unsigned int i;
    for (i=0; i<len; i++)
    {
        unsigned int c = txt[i];
        if (c<'0' || c>'9') { break; }
        v = (v<<3) + v + v + (c-'0');  // multiply by 10 and add next digit
    }
    return v;
}

Value parsebasicvalue(unsigned char* txt, int len)
{
    Value v;
    // some literals
    if (txt[0]=='#') 
    {
        if (len==2 && (txt[1]=='f' || txt[1]=='F')) 
        { 
            v.basic.type = TYPE_BOOL; 
            v.basic.value = 0;
        }
        else if (len==2 && (txt[1]=='t' || txt[1]=='T')) 
        { 
            v.basic.type = TYPE_BOOL; 
            v.basic.value = 1;
        }
        else
        {
            v.basic.type = TYPE_EMPTY;
        }
    }
    // accept negative numbers
    else if (txt[0]=='-' && len>1 && txt[1]>='0' && txt[1]<='9')
    {
        unsigned long int u = parsepositive(txt,len);
        unsigned long int i;
        if (u==0x8000000) { i = -2147483648; }
        else if (u<=0x7fffffff) { i= - ((long int) u); }
        else { i = 0; }
        ENSUREPAIR0();
        v = make_number(i);
    }
    // accept numbers
    else if (txt[0]>='0' && txt[0]<='9') 
    {
        unsigned long int u = parsepositive(txt,len);
        if (u>0x7fffffff) { u=0; }
        ENSUREPAIR0();
        v = make_number((signed long int)u);
    }
    // default to symbol
    else 
    {
        char tmp = txt[len];
        txt[len] = '\0'; // temporarily insert string delimiter
        v.basic.type = TYPE_SYMBOL;
        v.basic.value = getsymbol(txt); 
        txt[len] = tmp;
    }
    return v;
}

#define THIS c=buffer[cursor]
#define NEXT cursor++; THIS
#define QUOTE 39
#define DOUBLEQUOTE 34
Value readvalue()
{
    int start;
    unsigned char c;
    Value empty;
    empty.basic.type=TYPE_EMPTY;
    
    // skip whitespaces or illegal characters
    THIS;
    while (c && (c<=32 || c==')' || c=='.')) { NEXT; }
    // when line ended without anything, use the Undefined value here
    if (!c) 
    { 
        Value v;
        v.basic.type = TYPE_UNDEFINED;
        return v;
    }

    // found quotation mark as shortcut for (quote .. )
    if (c==QUOTE)
    {
        Value q,v,l,x;
        NEXT;
        q.basic.type = TYPE_SYMBOL;
        q.basic.value = getsymbol("quote");
        v = readvalue();
        ENSUREPAIR1(v);
        MAKEPAIR(x, v, empty);
        ENSUREPAIR1(x);
        MAKEPAIR(l, q, x);
        return l;
    }
    // double quote starts a string
    else if (c==DOUBLEQUOTE)
    {
        Value str,last,n;
        ENSUREPAIR0();
        MAKEPAIR(str,empty,empty);
        str.basic.type |= TYPE_STRING;
        H(str).basic.type = TYPE_NUMBER;
        H(str).basic.value = 0;
        last = str;
        NEXT;
        while (c!=DOUBLEQUOTE)
        {
            if (!c) { receiveline("|",0); THIS; }  // request follow-up line           
            else    // need to append character to string
            { 
                unsigned int x = H(last).basic.value;
                if (x==0) { H(last).basic.value = c; }
                else if ((x&0xff00) == 0) { H(last).basic.value = x | (((unsigned int)c)<<8); }
                else 
                {
                    ENSUREPAIR1(str);
                    MAKEPAIR(n,empty,empty);
                    T(last) = n;
                    last = n;
                    H(n).basic.type = TYPE_NUMBER;
                    H(n).basic.value = c;
                }
                NEXT;
            }
        }
        NEXT;
        return str;
    }
    // parse a list
    else if (c=='(') 
    {
        Pair* tail = NULL;
        int founddot = 0;
        NEXT;
        while (c!=')')
        {
            if (!c) { receiveline("|",0); THIS; }  // request follow-up line
            else if (c<=32) { NEXT; }
            else if (c=='.') { founddot = 1; NEXT; }
            else if (founddot) 
            {
                if (tail) { tail->_1 = readvalue(); }
                else { readvalue(); }
                THIS;
            }
            else 
            {
                Value n,v;
                v=readvalue();
                ENSUREPAIR1(v);
                MAKEPAIR(n,v,empty);
                if (tail)  // extend list if already begun 
                { 
                    tail->_1 = n; 
                }
                else    // keep list begin on stack for future use and to avoid it being recycled
                {  
                    PUSH(n); // keep it on stack to avoid it being recycled
                }
                tail = n.pair;
                THIS;
            }
        }
        NEXT;
        // when a list was actually created, pop off the stack
        if (tail) 
        {
            return POP();
        }
        else
        {
            Value r;
            r.basic.type = TYPE_EMPTY;
            return r;
        }
    }
    
    // read whole token
    start = cursor;
    while (c>32 && c!='(' && c!=')' && c!='.' && c!=QUOTE) { NEXT; }
    // parse basic value
    return parsebasicvalue(buffer+start,cursor-start);
}

void writevalue(Value v)
{
    switch (v.basic.type)
    {
        case TYPE_UNDEFINED: 
            printf("#undefined");
            break;
        case TYPE_EMPTY: 
            printf("()");
            break;
        case TYPE_BOOL:
            putchar('#');
            putchar(v.basic.value ? 't' : 'f');
            break;
        case TYPE_NUMBER:
            {
                printf("%u", v.basic.value);
            }
            break;
        case TYPE_SYMBOL: 
            {
                printf("%s",(getidentifier(v.basic.value)));
            }
            break;
        case TYPE_BUILTIN:
            printf ("#%u", v.basic.value);
            break;        
        default:  // everything else is probably a referene
            if PAIR(v)
            {
                putchar('(');
                writevalue(H(v));
                v=T(v);
                while (PAIR(v))
                {
                    putchar(' ');
                    writevalue(H(v));
                    v=T(v);
                }
                // abnormal list end
                if (!EMPTY(v))
                {
                    printf(" . ");
                    writevalue(v);
                }
                putchar(')');
            }
            else if (CONTINUATION(v))
            {
                printf(EMPTY(H(v)) ? "#C:used" : "#C:waiting");
            }
            else if (LARGENUMBER(v))
            {
                int dummy;
                printf("%ld", extract_number(v, &dummy));
            }
            else if (STRING(v))
            {
                while (PAIR(v) || STRING(v))
                {
                    unsigned int x = H(v).basic.value;
                    if (x & 0xff) { printf("%c",x & 0xff); }
                    if (x & 0xff00) { printf("%c",(x>>8) & 0xff); }
                    v = T(v);
                }
            }
            else
            {
                printf("?%04x%04x", v.basic.type, v.basic.value);
            }
            break;
    }
}

