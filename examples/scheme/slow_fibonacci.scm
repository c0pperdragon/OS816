; extra slow implementation to test interpreter performance
( define (fib n)
  ( if (< n 2)
    n
    (+ (fib (- n 1)) (fib (- n 2))) ) )
(fib 4)
