# Fast Food Kitchen Simulator (SO – Temat 4)

Wieloprocesowy symulator kuchni fast food w języku C (Linux, IPC System V).

## Struktura projektu (stan aktualny)

- `Makefile` – reguły kompilacji dla wszystkich 4 procesów (`kierownik`, `dostawca`, `pracownik`, `odbiorca`) oraz czyszczenia (`make clean`).
- `common.h` – wspólne stałe, definicje składników i dań, struktura pamięci dzielonej (`SharedState`), komunikatów (`OrderMsg`) oraz indeksy semaforów.
- `common.c` – implementacja funkcji wspólnych:
  - obsługa błędów (`handle_error`) i walidacja wejścia (`read_int_validated`),
  - operacje na semaforach (`sem_lock`, `sem_unlock`, `sem_wait_interruptible`) oraz funkcje budzące procesy (`wake_all_suppliers`, `wake_all_workers`, `wake_pickup`),
  - zsynchronizowane logowanie do terminala i pliku `simulation.log` (prawa `0600`),
  - zapis, odczyt i reset stanu magazynu (`magazyn_state.txt`, prawa `0600`).
- `dostawca.c` – kompletny proces dostawcy (1..4):
  - obsługa sygnałów (`SIGUSR1`, `SIGUSR2`, `SIGTERM`, `SIGINT`),
  - podłączenie do pamięci dzielonej i semaforów (prawa `0600`),
  - logika anty-zakleszczeniowa (`can_deposit`) z rezerwacją miejsca dla brakujących składników oraz priorytetowy wybór braków,
  - usypianie na semaforze bez aktywnego czekania (*busy-waiting*) i losowy czas dostawy.
- `pracownik.c` – kompletny proces pracownika stanowiska (1..3):
  - obsługa sygnałów (`SIGUSR1`, `SIGUSR2`, `SIGTERM`, `SIGINT`) i podłączenie IPC (`0600`),
  - odbieranie zamówień dla swojego stanowiska z kolejki komunikatów (`msgrcv`),
  - czekanie na składniki na semaforze (`SEM_WORK_BASE`), pobieranie składników z budzeniem dostawców (`wake_all_suppliers`),
  - losowy czas przygotowania dania, odkładanie na wydawkę i budzenie odbiorcy (`wake_pickup`).

## Kompilacja (etap częściowy)

Na obecnym etapie można skompilować ukończone moduły:

```bash
make dostawca
make pracownik
make clean
```

## TODO

- [ ] Implementacja procesu `odbiorca.c`
- [ ] Implementacja procesu głównego `kierownik.c`
- [ ] Pełne testy integracyjne na serwerze (sygnały, `ipcs`, brak zombie)