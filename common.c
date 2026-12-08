#include "common.h" //dolacza wspolny plik naglowkowy projektu

const IngredientInfo INGREDIENTS[NUM_INGREDIENTS] = { //definiuje tablice wszystkich skladnikow
    {"Bulka", 1, 1}, //skladnik bulka zajmuje 1 jednostke od dostawcy 1
    {"Bulka weganska", 1, 1}, //skladnik bulka weganska zajmuje 1 jednostke od dostawcy 1
    {"Kotlet wolowy", 1, 2}, //skladnik kotlet wolowy zajmuje 1 jednostke od dostawcy 2
    {"Filet z kurczaka", 1, 2}, //skladnik filet z kurczaka zajmuje 1 jednostke od dostawcy 2
    {"Chrupiacy boczek", 3, 2}, //skladnik boczek zajmuje 3 jednostki od dostawcy 2
    {"Sos", 2, 3}, //skladnik sos zajmuje 2 jednostki od dostawcy 3
    {"Sos BBQ", 2, 3}, //skladnik sos bbq zajmuje 2 jednostki od dostawcy 3
    {"Ser cheddar", 3, 3}, //skladnik ser cheddar zajmuje 3 jednostki od dostawcy 3
    {"Kotlet roslinny", 1, 4}, //skladnik kotlet roslinny zajmuje 1 jednostke od dostawcy 4
    {"Dodatki warzywne", 2, 4} //skladnik dodatki warzywne zajmuje 2 jednostki od dostawcy 4
};

const DishInfo DISHES[NUM_DISHES] = { //definiuje tablice przepisow wszystkich dan
    {"Hamburger", 1, {1, 0, 1, 0, 0, 1, 0, 0, 0, 1}}, //przepis na hamburgera na stanowisku 1
    {"Cheeseburger", 1, {1, 0, 1, 0, 0, 1, 0, 1, 0, 1}}, //przepis na cheeseburgera na stanowisku 1
    {"Burger premium", 1, {1, 0, 1, 0, 1, 0, 1, 0, 0, 1}}, //przepis na burgera premium na stanowisku 1
    {"Kanapka z drobiem", 2, {1, 0, 0, 1, 0, 1, 0, 0, 0, 1}}, //przepis na kanapke z drobiem na stanowisku 2
    {"Burger wegetarianski", 3, {1, 0, 0, 0, 0, 0, 1, 0, 1, 1}}, //przepis na burgera wege na stanowisku 3
    {"Burger weganski", 3, {0, 1, 0, 0, 0, 0, 1, 0, 1, 1}} //przepis na burgera weganskiego na stanowisku 3
};

void handle_error(const char *context, int fatal) { //definiuje wlasna funkcje obslugi bledow systemowych
    int saved = errno; //zapisuje aktualna wartosc zmiennej errno przed wypisaniem
    fprintf(stderr, "%s[ERROR] (PID %d, errno=%d) %s: ", COL_RED, getpid(), saved, context); //wypisuje naglowek bledu na stderr
    errno = saved; //przywraca zapisana wartosc zmiennej errno dla perror
    perror(""); //wypisuje systemowy opis bledu za pomoca perror
    fprintf(stderr, "%s", COL_RESET); //resetuje kolor tekstu na wyjsciu bledow
    if (fatal) { //sprawdza czy blad ma zakonczyc dzialanie procesu
        exit(EXIT_FAILURE); //konczy proces z kodem bledu
    } //koniec warunku krytycznego bledu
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
    }
}

void print_banner(void) { //definiuje funkcje wyswietlajaca baner startowy
    printf("%s=== FAST FOOD KITCHEN SIMULATOR (TOPIC 4) ===%s\n", COL_BLUE, COL_RESET); //wypisuje kolorowy tytul programu
}

void sem_lock(int semid, int sem_num) { //definiuje funkcje zajmujaca wybrany semafor
    struct sembuf op = { (unsigned short)sem_num, -1, 0 }; //tworzy strukture operacji zmniejszenia semafora o 1
    while (semop(semid, &op, 1) == -1) { //wykonuje operacje na semaforze
        if (errno == EINTR) continue; //ponawia operacje jesli przerwal ja sygnal
        if (errno == EIDRM || errno == EINVAL) exit(EXIT_SUCCESS); //konczy proces jesli semafor zostal usuniety
        handle_error("sem_lock", 1); //zglasza krytyczny blad operacji semop
    }
}

void sem_unlock(int semid, int sem_num) { //definiuje funkcje zwalniajaca wybrany semafor
    struct sembuf op = { (unsigned short)sem_num, 1, 0 }; //tworzy strukture operacji zwiekszenia semafora o 1
    while (semop(semid, &op, 1) == -1) { //wykonuje operacje podniesienia semafora
        if (errno == EINTR) continue; //ponawia operacje po przerwaniu sygnalem
        if (errno == EIDRM || errno == EINVAL) return; //przerywa jesli zbior semaforow juz nie istnieje
        handle_error("sem_unlock", 0); //loguje niekrytyczny blad zwalniania semafora
        return; //wychodzi z funkcji po zgloszeniu bledu
    }
}

int sem_wait_interruptible(int semid, int sem_num) { //definiuje funkcje czekania przerywanego sygnalem
    struct sembuf op = { (unsigned short)sem_num, -1, 0 }; //przygotowuje operacje blokujacego czekania na semaforze
    if (semop(semid, &op, 1) == -1) { //wywoluje operacje semop bez automatycznego wznawiania
        if (errno == EINTR || errno == EIDRM || errno == EINVAL) return -1; //zwraca -1 gdy sygnal lub usuniecie przerwalo czekanie
        handle_error("sem_wait_interruptible", 1); //zglasza nieoczekiwany blad systemowy
    }
    return 0; //zwraca 0 po pomyslnym obudzeniu procesu
}

void wake_all_suppliers(int semid, SharedState *st) { //definiuje funkcje budzaca spiacych dostawcow
    for (int i = 0; i < NUM_SUPPLIERS; i++) { //iteruje po wszystkich czterech dostawcach
        if (st->sup_waiting[i]) { //sprawdza czy dany dostawca aktualnie czeka
            st->sup_waiting[i] = 0; //zeruje flage oczekiwania przed obudzeniem
            sem_unlock(semid, SEM_SUP_BASE + i); //podnosi indywidualny semafor dostawcy
        } //koniec warunku oczekiwania dostawcy
    }
}

void wake_all_workers(int semid, SharedState *st) { //definiuje funkcje budzaca spiacych pracownikow
    for (int i = 0; i < NUM_STATIONS; i++) { //iteruje po wszystkich trzech stanowiskach
        if (st->work_waiting[i]) { //sprawdza czy dany pracownik aktualnie czeka
            st->work_waiting[i] = 0; //zeruje flage oczekiwania pracownika
            sem_unlock(semid, SEM_WORK_BASE + i); //podnosi indywidualny semafor pracownika
        } //koniec warunku oczekiwania pracownika
    }
}

void wake_pickup(int semid, SharedState *st) { //definiuje funkcje budzaca spiacego odbiorce dan
    if (st->pickup_waiting) { //sprawdza czy odbiorca aktualnie czeka na danie
        st->pickup_waiting = 0; //zeruje flage oczekiwania odbiorcy
        sem_unlock(semid, SEM_PICKUP); //podnosi semafor odbiorcy dan
    } //koniec warunku oczekiwania odbiorcy
}

static void format_timestamp(char *buf, size_t size) { //definiuje pomocnicza funkcje formatujaca aktualny czas
    time_t now = time(NULL); //pobiera aktualny czas systemowy
    struct tm tm_now; //struktura na lokalny czas rozbity na pola
    localtime_r(&now, &tm_now); //konwertuje czas na format lokalny bezpieczny watkowo
    snprintf(buf, size, "%02d:%02d:%02d", tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec); //zapisuje godzine minute i sekunde do bufora
}

static void write_log_file(const char *line) { //definiuje funkcje dopisujaca linie logu do pliku
    int fd = open(LOG_FILE, O_WRONLY | O_CREAT | O_APPEND, 0600); //otwiera plik logu z minimalnymi prawami 0600
    if (fd != -1) { //sprawdza czy otwarcie pliku powiodlo sie
        if (write(fd, line, strlen(line)) == -1) { //zapisuje linie logu do pliku tekstowego
            handle_error("write log", 0); //zglasza ewentualny blad zapisu do pliku
        } //koniec sprawdzenia wyniku write
        close(fd); //zamyka deskryptor pliku logow
    } else { //obsluguje przypadek nieudanego otwarcia pliku
        handle_error("open log", 0); //zglasza blad otwarcia pliku logow
    } //koniec warunku otwarcia pliku
}

void log_event(int semid, const char *color, const char *who, const char *fmt, ...) { //definiuje funkcje logujaca zdarzenia
    char msg[512]; //bufor na sformatowana tresc komunikatu
    char ts[16]; //bufor na znacznik czasu logu
    char line[640]; //bufor na pelna linie logu
    format_timestamp(ts, sizeof(ts)); //wypelnia bufor aktualnym czasem
    va_list args; //deklaruje liste zmiennych argumentow funkcji
    va_start(args, fmt); //inicjalizuje pobieranie argumentow po formacie
    vsnprintf(msg, sizeof(msg), fmt, args); //formatuje tresc komunikatu do bufora msg
    va_end(args); //konczy przetwarzanie listy argumentow
    snprintf(line, sizeof(line), "[%s] [%s | PID %d] %s\n", ts, who, getpid(), msg); //sklada pelna linie logu z czasem i pid
    sem_lock(semid, SEM_LOG); //blokuje semafor logow aby uniknac mieszania linii
    printf("%s%s%s", color, line, COL_RESET); //wypisuje kolorowy log na standardowe wyjscie
    fflush(stdout); //natychmiast oproznia bufor terminala
    write_log_file(line); //dopisuje linie logu do pliku tekstowego
    sem_unlock(semid, SEM_LOG); //zwalnia semafor logow dla innych procesow
}