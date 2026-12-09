// main loop to read, evaluate, print

#include <stdio.h>
#include <stdlib.h>
#include "data.h"
#include "io.h"
#include "evaluate.h"

int main(int arc, char** argv)
{
    int hadfirstline = 0;
    printf("Scheme interpreter by c0pperdragon, 2026.\n");
    
    initialize_data();
    initialize_evaluator();
    
    for (;;)
    {
        Value v;
        unsigned char prompt[16];
        
        RESETSTACK(); 
        
        sprintf(prompt, "%ld ]", pairs_used());
        receiveline(prompt,hadfirstline);
        hadfirstline = 1;
        
        v = readvalue();
        if (!UNDEFINED(v)) 
        { 
            v = evaluate_toplevel(v);
            if (!UNDEFINED(v) )
            {
                writevalue(v);
                printf("\n");
            }
        }
    }
    return 0;
}
