#include "common.h"

const IngredientInfo INGREDIENTS[NUM_INGREDIENTS] = { //inicjalizacja tablicy skladnikow
    {"Bulka", 1, 1}, //1 jednostka od dostawcy 1
    {"Bulka weganska", 1, 1},
    {"Kotlet wolowy", 1, 2}, //1 jednostka od dostawcy 2
    {"Filet z kurczaka", 1, 2},
    {"Chrupiacy boczek", 3, 2}, //3 jednostki od dostawcy 2
    {"Sos", 2, 3}, //2 jednostki od dostawcy 3
    {"Sos BBQ", 2, 3},
    {"Ser cheddar", 3, 3} //3 jednostki od dostawcy 3
    {"Kotlet roslinny", 1, 4}, //1 jednostka od dostawcy 4
    {"Dodatki warzywne", 2, 4}   
}; //koniec w/w inicjalizacji

const DishInfo DISHES[NUM_DISHES] = {
    {"Hamburger", 1, {1, 0, 1, 0, 0, 1, 0, 0, 0, 1}}, //przepis na hamburgera na stanowisku 1
    {"Cheeseburger", 1, {1, 0, 1, 0, 0, 1, 0, 1, 0, 1}},
    {"Burger premium", 1, {1, 0, 1, 0, 1, 0, 1, 0, 0, 1}},
    {"Kanapka z drobiem", 2, {1, 0, 0, 1, 0, 1, 0, 0, 0, 1}},
    {"Burger wegetarianski", 3, {1, 0, 0, 0, 0, 0, 1, 0, 1, 1}},
    {"Burger weganski", 3, {0, 1, 0, 0, 0, 0, 1, 0, 1, 1}}   
};

void handle_error(const char *context, int fatal){
    int saved=errno; //zapisuje wartosc zmiennej errno przed wypisaniem
    fprintf(stderr, "%s[ERROR] (PID %d, errno=%d) %s: ", COL_RED, getpid(), saved, context); //naglowek bledu na stderr
    errno = saved; //przywraca zapisana wartosc zmiennej errno dla perror
    perror(""); //wypisuje systemowy opis bledu za pomoca perror
    fprintf(stderr, "%s", COL_RESET);
    if (fatal) {
        exit(EXIT_FAILURE); //konczy proces z kodem bledu
    }
    int read_int_validated(const char *prompt, int min_val, int max_val) { //definiuje funkcje wczytujaca i walidujaca liczbe
    char buf[64]; //deklaruje bufor tekstowy na dane z klawiatury
    while (1) { //rozpoczyna petle pytajaca az do podania poprawnej liczby
        printf("%s [%d..%d]: ", prompt, min_val, max_val); //wyswietla zachete z dozwolonym zakresem
        fflush(stdout); //oproznia bufor wyjscia aby tekst pojawil sie od razu
        if (!fgets(buf, sizeof(buf), stdin)) { //wczytuje linie tekstu ze standardowego wejscia
            return min_val; //zwraca wartosc minimalna w razie konca strumienia
        } //koniec sprawdzenia bledow fgets
        char *end; //wskaznik na pierwszy nieprzetworzony znak po liczbie
        errno = 0; //zeruje errno przed wywolaniem funkcji konwersji
        long val = strtol(buf, &end, 10); //konwertuje napis na liczbe calkowita dziesietna
        if (errno != 0 || end == buf || (*end != '\n' && *end != '\0')) { //sprawdza poprawnosc formatu liczby
            printf("%sInvalid input. Enter a whole number.%s\n", COL_RED, COL_RESET); //informuje uzytkownika o blednym formacie
            continue; //przechodzi do kolejnej proby wczytania liczby
        } //koniec sprawdzania formatu
        if (val < min_val || val > max_val) { //sprawdza czy liczba miesci sie w zakresie
            printf("%sValue must be between %d and %d.%s\n", COL_RED, min_val, max_val, COL_RESET); //informuje o przekroczeniu zakresu
            continue; //ponawia probe wczytania wartosci
        } //koniec sprawdzania zakresu
        return (int)val; //zwraca poprawnie zwalidowana liczbe calkowita
    } //koniec petli walidacji
} //koniec funkcji read_int_validated
void print_banner(void) { //definiuje funkcje wyswietlajaca baner startowy
    printf("%s=== FAST FOOD KITCHEN SIMULATOR (TOPIC 4) ===%s\n", COL_BLUE, COL_RESET); //wypisuje kolorowy tytul programu
} //koniec funkcji print_banner