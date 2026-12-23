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

static void take_ingredients(SharedState *st, int dish_id) { //pobiera potrzebne skladniki z magazynu
    for (int i = 0; i < NUM_INGREDIENTS; i++) { //iteruje po skladnikach przepisu
        int need = DISHES[dish_id].req[i]; //pobiera wymagana liczbe sztuk skladnika
        if (need > 0) { //sprawdza czy skladnik jest potrzebny w przepisie
            st->stock[i] -= need; //odejmuje skladnik ze stanu magazynu
        }
    }
}

static int wait_for_ingredients(int station_id, int semid, SharedState *st, int dish_id) { //czeka na pojawienie sie skladnikow w magazynie
    (void)station_id; //tymczasowo nieuzywane przy aktywnym czekaniu
    while (!stop_flag && st->warehouse_open && !has_ingredients(st, dish_id)) { //czeka w petli dopoki brakuje skladnikow
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks na czas czekania
        usleep(100000); //czeka 100ms i sprawdza ponownie
        sem_lock(semid, SEM_MUTEX); //ponownie zajmuje muteks przed sprawdzeniem
    }
    if (stop_flag || !st->warehouse_open) { //sprawdza czy magazyn nadal jest otwarty
        sem_unlock(semid, SEM_MUTEX); //zwalnia muteks przed wyjsciem
        return 0; //sygnalizuje przerwanie pracy
    }
    return 1; //zwraca 1 z zablokowanym muteksem gdy skladniki sa gotowe
}

int main(void) { //tymczasowa funkcja main do testowania kompilacji pracownika
    setup_work_signals(); //testuje rejestracje sygnalow pracownika
    printf("pracownik init ok\n"); //wypisuje tymczasowy komunikat kontrolny
    return EXIT_SUCCESS; //konczy tymczasowy program testowy
}