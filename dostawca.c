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
    if (sigaction(SIGUSR1, &sa, NULL) == -1 || sigaction(SIGUSR2, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1) { //rejestruje obsluge sygnalow
        handle_error("dostawca sigaction", 1); //konczy proces w razie bledu rejestracji sygnalow
    }
}

static SharedState *attach_sup_ipc(int *semid_out) { //definiuje funkcje dolaczajaca ipc dostawcy
    key_t shm_key = ftok(FTOK_PATH, SHM_PROJ_ID); //generuje klucz pamieci dzielonej
    key_t sem_key = ftok(FTOK_PATH, SEM_PROJ_ID); //generuje klucz zbioru semaforow
    int shmid = shmget(shm_key, sizeof(SharedState), 0666); //pobiera identyfikator istniejacej pamieci dzielonej
    int semid = semget(sem_key, NUM_SEMS, 0666); //pobiera identyfikator istniejacych semaforow
    if (shmid == -1 || semid == -1) { //sprawdza czy zasoby ipc zostaly pobrane
        handle_error("dostawca ipc attach", 1); //zglasza krytyczny blad podlaczenia ipc
    }
    SharedState *st = (SharedState *)shmat(shmid, NULL, 0); //dolacza segment pamieci dzielonej do procesu
    if (st == (void *)-1) { //sprawdza czy dolaczenie pamieci powiodlo sie
        handle_error("dostawca shmat", 0); //zglasza blad shmat
    }
    *semid_out = semid; //zapisuje identyfikator semafora do parametru wyjsciowego
    return st; //zwraca wskaznik do struktury stanu wspoldzielonego
}

int main(void) { //tymczasowa funkcja main do testowania kompilacji dostawcy
    setup_sup_signals(); //testuje rejestracje sygnalow dostawcy
    printf("dostawca init ok\n"); //wypisuje tymczasowy komunikat kontrolny
    return EXIT_SUCCESS; //konczy tymczasowy program testowy
}