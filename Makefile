CC = gcc #wybiera kompilator gcc
CFLAGS = -Wall -Wextra -O2 -pthread #ustawia flagi ostrzezen optymalizacji i watkow
all: kierownik dostawca pracownik odbiorca #cel domyslny budujacy cztery programy
kierownik: kierownik.c common.c common.h #regula kompilacji procesu kierownika
	$(CC) $(CFLAGS) -o kierownik kierownik.c common.c #kompiluje plik wykonywalny kierownik
dostawca: dostawca.c common.c common.h #regula kompilacji procesu dostawcy
	$(CC) $(CFLAGS) -o dostawca dostawca.c common.c #kompiluje plik wykonywalny dostawca
pracownik: pracownik.c common.c common.h #regula kompilacji procesu pracownika
	$(CC) $(CFLAGS) -o pracownik pracownik.c common.c #kompiluje plik wykonywalny pracownik
odbiorca: odbiorca.c common.c common.h #regula kompilacji procesu odbiorcy
	$(CC) $(CFLAGS) -o odbiorca odbiorca.c common.c #kompiluje plik wykonywalny odbiorca
clean: #cel czyszczacy pliki wynikowe i logi
	rm -f kierownik dostawca pracownik odbiorca simulation.log magazyn_state.txt #usuwa binarki i pliki robocze