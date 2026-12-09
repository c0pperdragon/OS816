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

int parsepositive(unsigned char* txt, unsigned int len)
{
    unsigned int v = 0;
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
            v.basic.value.u = 0;
        }
        else if (len==2 && (txt[1]=='t' || txt[1]=='T')) 
        { 
            v.basic.type = TYPE_BOOL; 
            v.basic.value.u = 1;
        }
        else
        {
            v.basic.type = TYPE_EMPTY;
        }
    }
    // accept negative numbers
    else if (txt[0]=='-' && len>1 && txt[1]>='0' && txt[1]<='9')
    {
        v.basic.type = TYPE_NUMBER;
        v.basic.value.s = -parsepositive(txt+1,len-1);
    }
    // accept numbers
    else if (txt[0]>='0' && txt[0]<='9') 
    {
        v.basic.type = TYPE_NUMBER;
        v.basic.value.s = parsepositive(txt,len);
    }
    // default to symbol
    else 
    {
        char tmp = txt[len];
        txt[len] = '\0'; // temporarily insert string delimiter
        v.basic.type = TYPE_SYMBOL;
        v.basic.value.u = getsymbol(txt); 
        txt[len] = tmp;
    }
    return v;
}

#define THIS c=buffer[cursor]
#define NEXT cursor++; THIS
#define QUOTE 39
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
        q.basic.value.u = getsymbol("quote");
        v = readvalue();
        ENSUREPAIR1(v);
        MAKEPAIR(x, v, empty);
        ENSUREPAIR1(x);
        MAKEPAIR(l, q, x);
        return l;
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
            putchar(v.basic.value.s ? 't' : 'f');
            break;
        case TYPE_NUMBER:
            {
                printf("%d", v.basic.value.s);
            }
            break;
        case TYPE_SYMBOL: 
            {
                printf("%s",(getidentifier(v.basic.value.u)));
            }
            break;
        case TYPE_BUILTIN:
            printf ("#%u", v.basic.value.u);
            break;        
        default:  // everything else is probably a non-empty list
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
            else if PROTECTEDPAIR(v)
            {
                printf(EMPTY(H(v)) ? "#C:used" : "#C:waiting");
            }
            else
            {
                printf("?%04x%04x", v.basic.type, v.basic.value.u);
            }
            break;
    }
}

