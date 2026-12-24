#include "common.h" //dolacza wspolny plik naglowkowy projektu

static volatile sig_atomic_t stop_flag = 0; //flaga atomowa zakonczenia pracy pracownika

static void work_sig_handler(int sig) { //definiuje funkcje obslugi sygnalow pracownika
    if (sig == SIGUSR1 || sig == SIGUSR2 || sig == SIGTERM || sig == SIGINT) { //sprawdza sygnaly zakonczenia pracy
        stop_flag = 1; //ustawia flage zatrzymania pracownika
    }
}

static void setup_work_signals(void) { //definiuje funkcje rejestrujaca sygnaly pracownika
    struct sigaction sa; //deklaruje strukture konfiguracji sigaction
    memset(&sa, 0, sizeof(sa)); //zeruje pamiec struktury sigaction
    sa.sa_handler = work_sig_handler; //ustawia wskaznik na handler sygnalow
    sigemptyset(&sa.sa_mask); //czysci zbior blokowanych sygnalow
    if (sigaction(SIGUSR1, &sa, NULL) == -1 || sigaction(SIGUSR2, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1 || sigaction(SIGINT, &sa, NULL) == -1) { //rejestruje obsluge czterech sygnalow
        handle_error("pracownik sigaction", 1); //konczy proces w razie bledu sigaction
    }
}

static SharedState *attach_work_ipc(int *semid_out, int *msgid_out) { //definiuje funkcje podlaczajaca ipc pracownika
    key_t shm_key = ftok(FTOK_PATH, SHM_PROJ_ID); //generuje klucz pamieci dzielonej
    key_t sem_key = ftok(FTOK_PATH, SEM_PROJ_ID); //generuje klucz zbioru semaforow
    key_t msg_key = ftok(FTOK_PATH, MSG_PROJ_ID); //generuje klucz kolejki komunikatow
    int shmid = shmget(shm_key, sizeof(SharedState), 0600); //pobiera identyfikator pamieci dzielonej
    int semid = semget(sem_key, NUM_SEMS, 0600); //pobiera identyfikator zbioru semaforow
    int msgid = msgget(msg_key, 0600); //pobiera identyfikator kolejki komunikatow
    if (shmid == -1 || semid == -1 || msgid == -1) { //sprawdza poprawnosc pobranych zasobow ipc
        handle_error("pracownik ipc attach", 1); //konczy proces przy bledzie podlaczenia ipc
    }
    SharedState *st = (SharedState *)shmat(shmid, NULL, 0); //dolacza pamiec dzielona do przestrzeni procesu
    if (st == (void *)-1) { //sprawdza czy funkcja shmat zakonczyla sie powodzeniem
        handle_error("pracownik shmat", 1); //zglasza krytyczny blad dolaczenia pamieci
    }
    *semid_out = semid; //zwraca identyfikator semafora przez wskaznik
    *msgid_out = msgid; //zwraca identyfikator kolejki przez wskaznik
    return st; //zwraca wskaznik do struktury stanu wspoldzielonego
}

static int has_ingredients(const SharedState *st, int dish_id) { //sprawdza czy w magazynie sa wszystkie skladniki do dania
    for (int i = 0; i < NUM_INGREDIENTS; i++) { //iteruje po wszystkich skladnikach przepisu
        if (st->stock[i] < DISHES[dish_id].req[i]) { //sprawdza czy brakuje ktoregos skladnika
            return 0; //zwraca 0 gdy czegos brakuje
        }
    }
    return 1; //zwraca 1 gdy wszystkie skladniki sa dostepne
}

static void take_ingredients(int semid, SharedState *st, int dish_id) { //pobiera potrzebne skladniki z magazynu i zwalnia miejsce
    for (int i = 0; i < NUM_INGREDIENTS; i++) { //iteruje po skladnikach przepisu
        int need = DISHES[dish_id].req[i]; //pobiera wymagana liczbe sztuk skladnika
        if (need > 0) { //sprawdza czy skladnik jest potrzebny w przepisie
            st->stock[i] -= need; //odejmuje skladnik ze stanu magazynu
            st->used_units -= need * INGREDIENTS[i].units; //zmniejsza liczbe zajetych jednostek w magazynie
        }
    }
    wake_all_suppliers(semid, st); //budzi dostawcow czekajacych na wolne miejsce
}

static int wait_for_ingredients(int station_id, int semid, SharedState *st, int dish_id) { //czeka na pojawienie sie skladnikow bez busy waiting
    while (!stop_flag && st->kitchen_open && st->warehouse_open && !has_ingredients(st, dish_id)) { //czeka dopoki brakuje skladnikow
        st->work_waiting[station_id - 1] = 1; //oznacza pracownika jako oczekujacego
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed zablokowaniem na semaforze
        if (sem_wait_interruptible(semid, SEM_WORK_BASE + (station_id - 1)) == -1) { //zasypia na semaforze stanowiska
            if (stop_flag) return 0; //zwraca 0 bez blokowania muteksu po sygnale stopu
        }
        sem_lock(semid, SEM_MUTEX); //ponownie zajmuje muteks po obudzeniu
    }
    if (stop_flag || !st->kitchen_open || !st->warehouse_open) { //sprawdza czy kuchnia i magazyn nadal dzialaja
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed wyjsciem
        return 0; //sygnalizuje przerwanie pracy
    }
    return 1; //zwraca 1 z zablokowanym muteksem gdy skladniki sa gotowe
}

static int wait_for_container_space(int station_id, int semid, SharedState *st) { //czeka na wolne miejsce w pojemniku wydawczym
    int idx = station_id - 1; //indeks stanowiska w tablicach stanu
    while (!stop_flag && st->kitchen_open && st->container_count[idx] >= st->container_cap[idx]) { //czeka gdy pojemnik jest pelny
        st->work_waiting[idx] = 1; //oznacza pracownika jako oczekujacego na miejsce w pojemniku
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed zablokowaniem na semaforze
        if (sem_wait_interruptible(semid, SEM_WORK_BASE + idx) == -1) { //zasypia na semaforze stanowiska
            if (stop_flag) return 0; //zwraca 0 bez blokowania muteksu po sygnale stopu
        }
        sem_lock(semid, SEM_MUTEX); //ponownie zajmuje muteks po obudzeniu
    }
    if (stop_flag || !st->kitchen_open) { //sprawdza czy kuchnia nadal jest otwarta
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed wyjsciem
        return 0; //sygnalizuje przerwanie pracy
    }
    return 1; //zwraca 1 z zablokowanym muteksem gdy jest miejsce w pojemniku
}

static void worker_loop(int station_id, int semid, int msgid, SharedState *st, const char *tag) { //glowna petla odbierania zamowien i gotowania
    OrderMsg msg; //struktura na odebrane zamowienie z kolejki
    int idx = station_id - 1; //indeks stanowiska w tablicach stanu
    while (!stop_flag) { //petla dzialajaca dopoki nie przyjdzie sygnal zakonczenia
        ssize_t r = msgrcv(msgid, &msg, sizeof(OrderMsg) - sizeof(long), station_id, 0); //odbiera zamowienie przeznaczone dla tego stanowiska
        if (r == -1) { //sprawdza czy msgrcv zakonczylo sie bledem
            if (errno == EINTR) continue; //ponawia lub sprawdza stop_flag po przerwaniu sygnalem
            if (errno == EIDRM || errno == EINVAL) break; //konczy petle gdy kolejka zostala usunieta
            handle_error("pracownik msgrcv", 1); //zglasza nieoczekiwany blad kolejki
        }
        if (msg.dish_id < 0 || msg.dish_id >= NUM_DISHES) break; //traktuje niepoprawny indeks jako sygnal konca
        log_event(semid, COL_GREEN, tag, "Received order: %s", DISHES[msg.dish_id].name); //loguje przyjecie zamowienia
        sem_lock(semid, SEM_MUTEX); //blokuje dostep do pamieci dzielonej magazynu
        if (!wait_for_ingredients(station_id, semid, st, msg.dish_id)) break; //czeka na skladniki lub konczy prace
        take_ingredients(semid, st, msg.dish_id); //pobiera skladniki i budzi dostawcow
        int used = st->used_units; //kopiuje zajete miejsce do logu
        int cap = st->capacity_P; //kopiuje pojemnosc magazynu do logu
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks na czas gotowania
        log_event(semid, COL_GREEN, tag, "Cooking %s (warehouse=%d/%d)", DISHES[msg.dish_id].name, used, cap); //loguje rozpoczecie gotowania
        usleep((useconds_t)(400000 + (rand() % 600000))); //symuluje losowy czas przygotowania dania
        sem_lock(semid, SEM_MUTEX); //blokuje muteks przed odlozeniem gotowego dania
        if (!wait_for_container_space(station_id, semid, st)) break; //czeka na wolne miejsce w pojemniku wydawczym
        st->container_count[idx]++; //odklada gotowe danie do pojemnika stanowiska
        st->dishes_made[idx]++; //zwieksza licznik wyprodukowanych dan na stanowisku
        int c_cnt = st->container_count[idx]; //kopiuje stan pojemnika do logu
        int c_cap = st->container_cap[idx]; //kopiuje pojemnosc pojemnika do logu
        wake_pickup(semid, st); //budzi odbiorce czekajacego na gotowe danie
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks po odlozeniu dania
        log_event(semid, COL_GREEN, tag, "Finished %s (container=%d/%d)", DISHES[msg.dish_id].name, c_cnt, c_cap); //loguje zakonczenie gotowania
    }
}

int main(int argc, char *argv[]) { //funkcja glowna procesu pracownika
    if (argc != 2) { //sprawdza czy przekazano numer stanowiska
        fprintf(stderr, "Usage: %s <station_id 1..3>\n", argv[0]); //wypisuje instrukcje uruchomienia
        return EXIT_FAILURE; //konczy z kodem bledu argumentow
    }
    int station_id = atoi(argv[1]); //konwertuje numer stanowiska na liczbe calkowita
    if (station_id < 1 || station_id > NUM_STATIONS) { //waliduje poprawnosc numeru stanowiska
        fprintf(stderr, "Invalid station_id: %d\n", station_id); //wypisuje komunikat o blednym numerze
        return EXIT_FAILURE; //konczy program z bledem
    }
    setup_work_signals(); //rejestruje obsluge sygnalow dla pracownika
    int semid = -1; //zmienna na identyfikator semaforow
    int msgid = -1; //zmienna na identyfikator kolejki komunikatow
    SharedState *st = attach_work_ipc(&semid, &msgid); //podlacza zasoby ipc
    srand((unsigned int)(time(NULL) ^ (getpid() << 8))); //inicjalizuje generator liczb losowych
    char tag[32]; //bufor na etykiete stanowiska do logow
    snprintf(tag, sizeof(tag), "PRACOWNIK %d", station_id); //tworzy napis identyfikujacy pracownika
    log_event(semid, COL_GREEN, tag, "Station started."); //loguje uruchomienie stanowiska
    worker_loop(station_id, semid, msgid, st, tag); //uruchamia glowna petle pracownika
    log_event(semid, COL_YELLOW, tag, "Station stopping and exiting."); //loguje zakonczenie pracy stanowiska
    shmdt(st); //odlacza segment pamieci dzielonej przed wyjsciem
    return EXIT_SUCCESS; //konczy proces pracownika poprawnie
}