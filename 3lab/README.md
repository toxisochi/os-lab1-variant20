# Лабораторная 3 — вариант 20

Первые две строки ввода — разные имена новых выходных файлов. Следующие строки длиной до 10 символов включительно получает child1, остальные — child2. Дети разворачивают строки. Завершение ввода — Ctrl+D.

## Сборка и запуск из папки 3lab

```bash
g++ -Wall -Wextra -Wpedantic -pthread child1.cpp -o child1 -lrt
g++ -Wall -Wextra -Wpedantic -pthread child2.cpp -o child2 -lrt
g++ -Wall -Wextra -Wpedantic -pthread parent.cpp -o parent -lrt
./parent
```

Именованная POSIX shared memory отображается через mmap с MAP_SHARED. Для каждого ребёнка — empty (1) и ready (0). Имена включают PID родителя и номер ребёнка, передаются аргументами exec. Ожидание — обычный sem_wait, уведомление — sem_post. Длинные строки передаются частями, поэтому размер отображения не ограничивает длину строки. Ожидается корректный UTF-8; символы считаются по кодовым точкам. Используется только разрешённый std::string, ввод-вывод — read/write.

## Готовые тесты

```bash
./parent < tests/01_basic.txt
cat tests/01_basic_short.txt
cat tests/01_basic_long.txt
diff -u tests/01_basic_expected_short.txt tests/01_basic_short.txt
diff -u tests/01_basic_expected_long.txt tests/01_basic_long.txt
```

Если diff ничего не вывел, результат совпал. Наборы 02_utf8, 03_long, 04_empty и 05_no_final_newline запускаются аналогично. 06_invalid_path и 07_same_names должны вернуть ненулевой код. Подробности — tests/README.md.

Автоматическая проверка:

```bash
python3 tests/check_lab3.py
```

Существующие выходные файлы не перезаписываются (O_EXCL). Для повторного ручного запуска впишите новые имена в первые две строки входного файла. При штатной работе IPC-ресурсы освобождаются. Как и в простом примере преподавателя, авария участника может оставить другого в ожидании семафора; принудительное завершение может оставить именованные объекты.

[Пример преподавателя](https://gist.github.com/vladeemerr/3463db24df4f2386e98ec687f57a9949).
