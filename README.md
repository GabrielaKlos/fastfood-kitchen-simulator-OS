# fastfood-kitchen-simulator-OS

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

## Kompilacja (etap częściowy)

Na obecnym etapie można skompilować ukończony moduł dostawcy:

```bash
make dostawca
make clean
```

## TODO

- [ ] Implementacja procesu `pracownik.c`
- [ ] Implementacja procesu `odbiorca.c`
- [ ] Implementacja procesu głównego `kierownik.c`
- [ ] Pełne testy integracyjne na serwerze (sygnały, `ipcs`, brak zombie)