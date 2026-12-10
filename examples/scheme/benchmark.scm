; extra slow implementation to test interpreter performance
( define (fib n)
  ( if (< n 2)
    n
    (+ (fib (- n 1)) (fib (- n 2))) ) )
(fib 4)

; evaluator version  (fib 14) time    allocated pairs
; 3.12.              13.80 s
; 5.12.              4.6 s            2440
; 7.12.              4.5 s            2
; 10.12.             4.5 s            2 

; check tail-end recursive performance and allocations
( define (count down up)
  ( if (<= down 0)
    up
    (count (- down 1) (+ up 1)) ) )
