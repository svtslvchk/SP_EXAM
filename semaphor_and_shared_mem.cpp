#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <stdio.h>
#include <stdlib.h>
#define SHM_KEY 0x1234       // Ключ разделяемой памяти
#define SEM_KEY 0x5678       // Ключ семафоров
#define BUFFER_SIZE 10       // Размер буфера
// Структура разделяемых данных
typedef struct {
   int buffer[BUFFER_SIZE];
   int in;                  // Индекс записи
   int out;                 // Индекс чтения
} SharedData;


// Индексы семафоров в наборе
enum {
   SEM_MUTEX = 0,          // Взаимное исключение (бинарный)
   SEM_EMPTY = 1,          // Свободные слоты
   SEM_FULL  = 2           // Занятые слоты
};


// Операции с семафорами
void sem_wait(int semid, int sem_num) {
   struct sembuf op = {sem_num, -1, 0};
   semop(semid, &op, 1);
}



void sem_post(int semid, int sem_num) {
   struct sembuf op = {sem_num, 1, 0};
   semop(semid, &op, 1);
}


// Инициализация семафоров
void init_semaphores(int semid) {
   // Установка начальных значений. Необходимо добавить проверки в хорошем решении
   semctl(semid, SEM_MUTEX, SETVAL, 1);   // mutex = 1 (свободно)
   semctl(semid, SEM_EMPTY, SETVAL, BUFFER_SIZE); // empty = BUFFER_SIZE
   semctl(semid, SEM_FULL, SETVAL, 0);    // full = 0
}


int main() {
   // Создаем/подключаем разделяемую память
   int shmid = shmget(
       SHM_KEY,
       sizeof(SharedData),
       IPC_CREAT | 0666
   );
  
   SharedData *data = shmat(shmid, NULL, 0);
  
   // Инициализация структуры данных
   data->in = 0;
   data->out = 0;


   // Создаем набор из 3 семафоров
   int semid = semget(
       SEM_KEY,
       3,                  // Количество семафоров в наборе
       IPC_CREAT | 0666
   );
  
   init_semaphores(semid);  // Устанавливаем начальные значения



   // =================================================================
   // Producer Process
   // =================================================================
   if (fork() == 0) {
       while (1) {
           int item = get_item();  // Получаем данные
          
           sem_wait(semid, SEM_EMPTY);  // Ждем свободного места
           sem_wait(semid, SEM_MUTEX);   // Захватываем мьютекс
          
           // Критическая секция: запись в буфер
           data->buffer[data->in] = item;
           data->in = (data->in + 1) % BUFFER_SIZE;
           printf("Producer: wrote %d\n", item);
          
           sem_post(semid, SEM_MUTEX); // Освобождаем мьютекс
           sem_post(semid, SEM_FULL);  // Увеличиваем счетчик занятых слотов
          
           sleep(1);  // Задержка для наглядности
       }
       exit(0);
   }


   // =================================================================
   // Consumer Process
   // =================================================================
   if (fork() == 0) {
       while (1) {
           sem_wait(semid, SEM_FULL);   // Ждем данных
           sem_wait(semid, SEM_MUTEX);  // Захватываем мьютекс
           // Критическая секция: чтение из буфера
           int item = data->buffer[data->out];
           data->out = (data->out + 1) % BUFFER_SIZE;
           printf("Consumer: read %d\n", item);
           sem_post(semid, SEM_MUTEX); // Освобождаем мьютекс
           sem_post(semid, SEM_EMPTY); // Увеличиваем счетчик свободных слотов
           sleep(2);  // имитация работы
       }
       exit(0);
   }
   // Ожидаем завершения дочерних процессов
   wait(NULL);
   wait(NULL);
   // =================================================================
   // Очистка ресурсов (выполняется родительским процессом)
   // =================================================================
   shmdt(data);                          // Отсоединяем память
   shmctl(shmid, IPC_RMID, NULL);        // Удаляем сегмент памяти
   semctl(semid, 0, IPC_RMID, 0);        // Удаляем весь набор семафоров
   return 0;
}
