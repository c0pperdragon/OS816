// main loop to read, evaluate, print

#include <stdio.h>
#include <stdlib.h>
#include "data.h"
#include "io.h"
#include "evaluate.h"

int main(int arc, char** argv)
{
    puts("Scheme interpreter");
    initialize_symbols();
            
    receiveline(']',0);
    for (;;)
    {
        Value v = readvalue();
        if (!UNDEFINED(v)) 
        { 
            v = evaluate_toplevel(v);
            if (! UNDEFINED(v) )
            {
                writevalue(v);
                putchar('\n');
            }
        }
        receiveline(']',1);
    }
    return 0;
}
