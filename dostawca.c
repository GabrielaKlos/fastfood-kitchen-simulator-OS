#include "common.h" //dolacza wspolny naglowek z definicjami ipc

static volatile sig_atomic_t stop_flag = 0; //flaga atomowa zakonczenia pracy dostawcy
static volatile sig_atomic_t wh_closed_flag = 0; //flaga atomowa zamkniecia magazynu

static void sup_sig_handler(int sig) { //definiuje funkcje obslugi sygnalow dostawcy
    if (sig == SIGUSR1 || sig == SIGTERM || sig == SIGINT) { //sprawdza czy to sygnal zatrzymania dostaw
        stop_flag = 1; //ustawia flage zatrzymania dostawcy
    } else if (sig == SIGUSR2) { //sprawdza czy to sygnal zamkniecia magazynu
        wh_closed_flag = 1; //ustawia flage zamkniecia magazynu
    }
}

static void setup_sup_signals(void) { //definiuje funkcje rejestrujaca sygnaly dostawcy
    struct sigaction sa; //deklaruje strukture konfiguracji sigaction
    memset(&sa, 0, sizeof(sa)); //zeruje cala strukture sigaction
    sa.sa_handler = sup_sig_handler; //przypisuje wlasny handler sygnalow
    sigemptyset(&sa.sa_mask); //czysci maske blokowanych sygnalow
    if (sigaction(SIGUSR1, &sa, NULL) == -1 || sigaction(SIGUSR2, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1 || sigaction(SIGINT, &sa, NULL) == -1) { //rejestruje obsluge czterech sygnalow
        handle_error("dostawca sigaction", 1); //konczy proces w razie bledu rejestracji sygnalow
    }
}

static SharedState *attach_sup_ipc(int *semid_out) { //definiuje funkcje dolaczajaca ipc dostawcy
    key_t shm_key = ftok(FTOK_PATH, SHM_PROJ_ID); //generuje klucz pamieci dzielonej
    key_t sem_key = ftok(FTOK_PATH, SEM_PROJ_ID); //generuje klucz zbioru semaforow
    int shmid = shmget(shm_key, sizeof(SharedState), 0600); //pobiera identyfikator istniejacej pamieci dzielonej
    int semid = semget(sem_key, NUM_SEMS, 0600); //pobiera identyfikator istniejacych semaforow
    if (shmid == -1 || semid == -1) { //sprawdza czy zasoby ipc zostaly pobrane
        handle_error("dostawca ipc attach", 1); //zglasza krytyczny blad podlaczenia ipc
    }
    SharedState *st = (SharedState *)shmat(shmid, NULL, 0); //dolacza segment pamieci dzielonej do procesu
    if (st == (void *)-1) { //sprawdza czy dolaczenie pamieci powiodlo sie
        handle_error("dostawca shmat", 1); //zglasza krytyczny blad shmat
    }
    *semid_out = semid; //zapisuje identyfikator semafora do parametru wyjsciowego
    return st; //zwraca wskaznik do struktury stanu wspoldzielonego
}

static int can_deposit(const SharedState *st, int ing_id) { //definiuje funkcje zapobiegajaca zakleszczeniu magazynu
    int reserved = 0; //zmienna na liczbe jednostek zarezerwowanych dla brakujacych skladnikow
    for (int i = 0; i < NUM_INGREDIENTS; i++) { //przechodzi przez wszystkie skladniki w magazynie
        if (i != ing_id && st->stock[i] == 0) { //sprawdza czy innego skladnika jest zero sztuk
            reserved += INGREDIENTS[i].units; //rezerwuje miejsce na co najmniej jedna sztuke tego skladnika
        }
    }
    return (st->used_units + INGREDIENTS[ing_id].units + reserved <= st->capacity_P); //zwraca prawde jesli skladnik zmiesci sie z uwzglednieniem rezerw
}

static int collect_supplier_ingredients(int sup_id, int *my_ings) { //definiuje funkcje zbierajaca skladniki dostawcy
    int my_count = 0; //licznik znalezionych skladnikow dla tego dostawcy
    for (int i = 0; i < NUM_INGREDIENTS; i++) { //filtruje globalna tablice skladnikow
        if (INGREDIENTS[i].supplier_id == sup_id) { //sprawdza czy skladnik nalezy do tego dostawcy
            my_ings[my_count++] = i; //dodaje indeks skladnika do tablicy wynikowej
        }
    }
    return my_count; //zwraca liczbe skladnikow tego dostawcy
}

static int pick_supplier_ingredient(const SharedState *st, const int *my_ings, int my_count) { //definiuje funkcje wyboru skladnika do dostawy
    for (int i = 0; i < my_count; i++) { //sprawdza najpierw skladniki dostawcy o zerowym stanie
        if (st->stock[my_ings[i]] == 0) { //jesli skladnika brakuje wybiera go priorytetowo
            return my_ings[i]; //zwraca identyfikator brakujacego skladnika
        }
    }
    return my_ings[rand() % my_count]; //w przeciwnym razie losuje dowolny skladnik dostawcy
}

static int wait_for_warehouse_space(int sup_id, int semid, SharedState *st, int chosen) { //definiuje funkcje czekania na wolne miejsce w magazynie
    while (!stop_flag && !wh_closed_flag && st->suppliers_active && st->warehouse_open && !can_deposit(st, chosen)) { //czeka jesli magazyn nie ma miejsca
        st->sup_waiting[sup_id - 1] = 1; //oznacza siebie jako oczekujacego dostawce
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed zablokowaniem na semaforze
        if (sem_wait_interruptible(semid, SEM_SUP_BASE + (sup_id - 1)) == -1) { //zasypia bez busy waiting az zwolni sie miejsce
            if (stop_flag || wh_closed_flag) return 0; //zwraca 0 bez blokady muteksu po sygnale zakonczenia
        }
        sem_lock(semid, SEM_MUTEX); //ponownie zajmuje muteks po obudzeniu
    }
    if (stop_flag || wh_closed_flag || !st->suppliers_active || !st->warehouse_open) { //sprawdza czy symulacja nadal przyjmuje dostawy
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed zakonczeniem petli
        return 0; //sygnalizuje zakonczenie pracy dostawcy
    }
    return 1; //zwraca 1 z zablokowanym muteksem gdy mozna zlozyc dostawe
}

static void deliver_loop(int sup_id, int semid, SharedState *st, const char *tag) { //definiuje glowna petle dostarczania skladnikow
    int my_ings[NUM_INGREDIENTS]; //tablica indeksow skladnikow tego dostawcy
    int my_count = collect_supplier_ingredients(sup_id, my_ings); //pobiera liste skladnikow przypisanych do dostawcy
    while (!stop_flag && !wh_closed_flag) { //petla dzialajaca dopoki dostawca nie zostanie zatrzymany
        usleep((useconds_t)(300000 + (rand() % 600000))); //symuluje losowy czas miedzy dostawami
        if (stop_flag || wh_closed_flag) break; //przerywa natychmiast po odebraniu sygnalu stopu
        sem_lock(semid, SEM_MUTEX); //blokuje dostep do pamieci dzielonej magazynu
        int chosen = pick_supplier_ingredient(st, my_ings, my_count); //wybiera skladnik do dostarczenia
        if (!wait_for_warehouse_space(sup_id, semid, st, chosen)) break; //czeka na miejsce lub konczy gdy dostawy zatrzymane
        st->stock[chosen]++; //zwieksza ilosc dostarczonego skladnika o 1
        st->used_units += INGREDIENTS[chosen].units; //aktualizuje zajete miejsce w magazynie
        int now_stock = st->stock[chosen]; //kopiuje stan skladnika do logu
        int used = st->used_units; //kopiuje zajete jednostki do logu
        int cap = st->capacity_P; //kopiuje pojemnosc magazynu do logu
        wake_all_workers(semid, st); //budzi pracownikow czekajacych na skladniki
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks pamieci dzielonej
        log_event(semid, COL_CYAN, tag, "Delivered %-16s (stock=%d, warehouse=%d/%d)", INGREDIENTS[chosen].name, now_stock, used, cap); //zapisuje zdarzenie dostawy w logu
    }
}

int main(int argc, char *argv[]) { //definiuje funkcje glowna procesu dostawcy
    if (argc != 2) { //sprawdza czy przekazano numer dostawcy jako argument
        fprintf(stderr, "Usage: %s <supplier_id 1..4>\n", argv[0]); //wypisuje instrukcje uruchomienia
        return EXIT_FAILURE; //konczy z kodem bledu argumentow
    }
    int sup_id = atoi(argv[1]); //konwertuje numer dostawcy na liczbe calkowita
    if (sup_id < 1 || sup_id > NUM_SUPPLIERS) { //waliduje poprawnosc numeru dostawcy
        fprintf(stderr, "Invalid supplier_id: %d\n", sup_id); //wypisuje komunikat o blednym numerze
        return EXIT_FAILURE; //konczy program z bledem
    }
    setup_sup_signals(); //konfiguruje obsluge sygnalow dla dostawcy
    int semid = -1; //zmienna na identyfikator zbioru semaforow
    SharedState *st = attach_sup_ipc(&semid); //podlacza pamiec dzielona i semafory
    srand((unsigned int)(time(NULL) ^ (getpid() << 8))); //inicjalizuje generator liczb losowych
    char tag[32]; //bufor na etykiete dostawcy do logow
    snprintf(tag, sizeof(tag), "DOSTAWCA %d", sup_id); //tworzy napis identyfikujacy dostawce
    log_event(semid, COL_CYAN, tag, "Started delivering."); //loguje uruchomienie procesu dostawcy
    deliver_loop(sup_id, semid, st, tag); //uruchamia glowna petle dostaw
    log_event(semid, COL_YELLOW, tag, "Stopping deliveries and exiting."); //loguje zakonczenie pracy dostawcy
    shmdt(st); //odlacza segment pamieci dzielonej przed wyjsciem
    return EXIT_SUCCESS; //konczy proces dostawcy poprawnie
}