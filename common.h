#ifndef COMMON_H //zabezpiecza plik .h przed wielokrotnym dolaczeniem
#define COMMON_H //definiuje makrozabezpieczenie naglowka
#define _GNU_SOURCE //wlacza rozszerzenia gnu dla funkcji systemowych
#include <stdio.h> //funkcje wejscia i wyjscia
#include <stdlib.h> //funkcje ogolne typu exit, strtol
#include <string.h> //funkcje do obslugi napisow i pamieci
// #if defined(__unix__) || defined(__APPLE__)
#include <unistd.h> //wywolania systemowe posix typu fork, usleep
// #endif
#include <errno.h> //zmienna globalna errno do obslugi bledow
#include <fcntl.h> //flagi do otwierania plikow przez open
#include <signal.h> //struktury i funkcje do obslugi sygnalow
#include <time.h> //funkcje czasu do logow i losowania
#include <stdarg.h> //obsluga zmiennej liczby argumetnow
#include <sys/types.h> //typy systemowe tj. pid_t, key_t
#include <sys/ipc.h> //funkcje kluczy ipc jak ftok
#include <sys/shm.h> //funkcje pamieci dzielonej system v
#include <sys/sem.h> //funkcje semaforow
#include <sys/msg.h> //funkcje kolejek komunikatow
#include <sys/wait.h> //funkcje waitpid do odbierania procesow
#include <sys/resource.h> //strukture rlimit do sprawdzania limitu procesor
#define FTOK_PATH "." //sciezka katalogu do definiowania klucza ftok
#define SHM_PROJ_ID 'M' //id projektu dla pamieci dzielonej
#define SEM_PROJ_ID 'S' //id projektu dla zbioru semaforow
#define MSG_PROJ_ID 'Q' //id projektu dla kolejki komunikatow
#define LOG_FILE "simulation.log" //plik tekstowy z logami symulacji
#define STATE_FILE "magazyn_state.txt" //plik do zapisu stanu magazynu
#define NUM_SUPPLIERS 4 //liczba dostawcow skladnikow
#define NUM_STATIONS 3 //liczba stanowisk w kuchni
#define NUM_INGREDIENTS 10 //liczba rodzajow skladnikow
#define NUM_DISHES 6 //liczba gotowych dan
#define MSG_PICKUP_TYPE 4 //typ komunikatu w kolejce dla procesu odbiorcy dan
#define MIN_WAREHOUSE_P 20 //min pojemnosc magazynu zapobiegajaca zakleszczeniu
#define MAX_WAREHOUSE_P 10000 //max dozwolona pojemnosc magazynu
#define COL_RESET "\033[0m" //kod ansi resetujacy kolor tekstu w terminalu
#define COL_RED "\033[31m" //ansi czerwony
#define COL_GREEN "\033[32m" //ansi zielony
#define COL_YELLOW "\033[33m" //ansi zolty
#define COL_BLUE "\033[34m" //ansi niebieski
#define COL_CYAN "\033[36m" //ansi cyjanowy

typedef struct { //struktura opisujaca pojedynczy skladnik
    const char *name; //nazwa skladnika wyswietlana w logach
    int units; //liczba jednostek zajmowanych w magazynie
    int supplier_id; //numer dostawcy odpowiedzialnego za skladnik
} IngredientInfo;

typedef struct { //struktura opisujaca danie (sklad)
    const char *name; //nazwa gotowego dania
    int station_id; //stanowisko ktore przygotowuje to danie
    int req[NUM_INGREDIENTS]; //tablica wymaganych ilosci kazdego ze skladnikow
} DishInfo;

enum {
    SEM_MUTEX = 0, //semafor binarny chroniacy pamiec dzielona (SharedState)
    SEM_LOG, //semafor pilnujacy by dwa procesy nie wypisywaly tekstu w tej samej ms
    SEM_SUP_BASE, //poczatkowy id semaforowy usypiajacych dostawcow
    SEM_WORK_BASE = SEM_SUP_BASE + NUM_SUPPLIERS, //poczatkowy id semaforow pracownikow
    SEM_PICKUP = SEM_WORK_BASE + NUM_STATIONS, //semafor usypiajacy proces odbiorcy dan
    NUM_SEMS = SEM_PICKUP + 1 //laczna liczba semaforow przekazywana do semget() zeby wiadome bylo jak duza tablice stworzyc
};

union semun { //unia wymagana przez funkcje semctl w linux
    int val; //wartosc dla pojedynczego semafora
    struct semid_ds *buf; //bufor statystyk zbioru semaforow
    unsigned short *array; //tablica wartosci dla operacji setall
};

typedef struct { //struktura danych w pamieci dzielonej
    int capacity_P; //maksymalna pojemnosc magazynu w jednostkach, podawane na poczatku programu
    int used_units; //aktualnie zajete jednostki w magazynie
    int stock[NUM_INGREDIENTS]; //tablica aktualnych stanow kazdego skladnika np stock[0] to liczba bulek
    int container_cap[NUM_STATIONS]; //pojemnosci pojemnikow P1, P2, P3 podawane na starcie programu
    int container_count[NUM_STATIONS]; //ile gotowych burgerow aktualnie lezy w kazdym z 3 pojemnikow (pracownik zwieksza o 1 a odbiorca zmniejsza o 1)
    int dishes_made[NUM_STATIONS]; //licznik od poczatku dzialania programu ile kazde stanowisko wyprodukowalo dan
    int kitchen_open; //czy kuchnia jest otwarta (1 dziala, 0 zatrzymane) polecenie 1 lub 4 ustawia tu 0
    int warehouse_open; //czy magazyn jest otwarty, polecenie 2 lub 4 ustawia tu 0
    int suppliers_active; //czy dostawcy maja przywozic dalej skladniki czy juz nie, 3 lub 4 ustawia tu 0
    int sup_waiting[NUM_SUPPLIERS]; //4 flagi dla dostawcow, jesli magazyn jest pelny dostawca 1 wpisuje sobie sup_waiting[0] = 1 i idzie spac; pracownik zwolni miejsce patrzy na tablice i budzi spiacych
    int work_waiting[NUM_STATIONS]; //3 flagi dla pracownikow jak czekaja na brakujacy skladnik albo wolne miejsce w pojemniku
    int pickup_waiting; //1 flaga dla odbiorcy czeka az w pojemniku pojawi sie gotowe danie
} SharedState;
typedef struct { //definiuje strukture komunikatu zamowienia
    long mtype; //typ komunikatu odpowiadajacy odbiorcy komunikatu
    int dish_id; //id wylosowanego dania do przygotowania
} OrderMsg; //nazwa typu komunikatu kolejki
extern const IngredientInfo INGREDIENTS[NUM_INGREDIENTS]; //deklaracja globalnej tablicy skladnikow
extern const DishInfo DISHES[NUM_DISHES]; //deklaracja globalnej tablicy przepisow
void handle_error(const char *context, int fatal); //deklaracja funkcji obslugi bledow systemowych
int read_int_validated(const char *prompt, int min_val, int max_val); //deklaracja funkcji walidacji wejscia
void print_banner(void); //deklaracja funkcji wyswietlajacej naglowek programu
void sem_lock(int semid, int sem_num); //deklaracja funkcji opuszczajacej semafor
void sem_unlock(int semid, int sem_num); //deklaracja funkcji podnoszacej semafor
int sem_wait_interruptible(int semid, int sem_num); //deklaracja funkcji czekania przerywanego sygnalem
void wake_all_suppliers(int semid, SharedState *st); //deklaracja funkcji budzacej wszystkich dostawcow
void wake_all_workers(int semid, SharedState *st); //deklaracja funkcji budzacej wszystkich pracownikow
void wake_pickup(int semid, SharedState *st); //deklaracja funkcji budzacej proces odbiorcy dan
void log_event(int semid, const char *color, const char *who, const char *fmt, ...); //deklaracja funkcji logujacej
int save_warehouse_state(const SharedState *st); //deklaracja funkcji zapisujacej stan magazynu
int load_warehouse_state(SharedState *st); //deklaracja funkcji odczytujacej stan magazynu
void reset_warehouse_state(SharedState *st); //deklaracja funkcji zerujacej stan magazynu
#endif //koniec zabezpieczenia pliku naglowkowego