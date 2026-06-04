qsim: src/main.c src/parser.c src/qsim.c
	gcc -Wall -Iinclude -pthread src/main.c src/parser.c src/qsim.c -o qsim

clean:
	rm -f qsim src/*.o