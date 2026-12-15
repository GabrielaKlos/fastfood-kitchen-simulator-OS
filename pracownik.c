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
    if (sigaction(SIGUSR1, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1 || sigaction(SIGINT, &sa, NULL) == -1) { //rejestruje obsluge sygnalow
        handle_error("pracownik sigaction", 1); //konczy proces w razie bledu sigaction
    }
}

static SharedState *attach_work_ipc(int *semid_out, int *msgid_out) { //definiuje funkcje podlaczajaca ipc pracownika
    key_t shm_key = ftok(FTOK_PATH, SHM_PROJ_ID); //generuje klucz pamieci dzielonej
    key_t sem_key = ftok(FTOK_PATH, SEM_PROJ_ID); //generuje klucz zbioru semaforow
    key_t msg_key = ftok(FTOK_PATH, MSG_PROJ_ID); //generuje klucz kolejki komunikatow
    int shmid = shmget(shm_key, sizeof(SharedState), 0666); //pobiera identyfikator pamieci dzielonej
    int semid = semget(sem_key, NUM_SEMS, 0666); //pobiera identyfikator zbioru semaforow
    int msgid = msgget(msg_key, 0666); //pobiera identyfikator kolejki komunikatow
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

int main(void) { //tymczasowa funkcja main do testowania kompilacji pracownika
    setup_work_signals(); //testuje rejestracje sygnalow pracownika
    printf("pracownik init ok\n"); //wypisuje tymczasowy komunikat kontrolny
    return EXIT_SUCCESS; //konczy tymczasowy program testowy
}