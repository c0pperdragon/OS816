; extra slow implementation to test interpreter performance
( define (fib n)
  ( if (< n 2)
    n
    (+ (fib (- n 1)) (fib (- n 2))) ) )
(fib 4)

; evaluator version  (fib 14) time    allocated pairs
; 3.12. 12:52        13.80 s
; 5.12. 17:39        4.60 s           2440
; 7.12. 14:14        4.50 s           2

; check tail-end recursive performance and allocations
( define (count down up)
  ( if (<= down 0)
    up
    (count (- down 1) (+ up 1)) ) )
