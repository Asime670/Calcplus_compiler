# CALC+ front end

Scanner (`src/scanner.l`) and parser (`src/parser.y`) for the typed calculator.

```bash
sudo apt install bison flex
make
make check
./calcplus tests/valid/sample.calc
```

`./calcplus` only checks that a file is legal. It prints `syntax error: line N: ...` when it is not.
