CC = gcc  # Выбираем компилятор GCC.
CFLAGS = -std=c11 -Wall -Wextra -Werror -O2  # Задаём стандарт C11, предупреждения, ошибки вместо предупреждений и оптимизацию O2.
all: parent child  # Цель по умолчанию: собрать обе программы.
parent: parent.c common.h  # Для сборки parent нужны parent.c и common.h.
	# Компилируем родительскую программу в отдельный исполняемый файл.
	$(CC) $(CFLAGS) parent.c -o parent
child: child.c common.h  # Для сборки child нужны child.c и common.h.
	# Компилируем дочернюю программу в отдельный исполняемый файл.
	$(CC) $(CFLAGS) child.c -o child
clean:  # Цель удаления результатов сборки.
	# Удаляем исполняемые файлы, не затрагивая исходники.
	rm -f parent child
.PHONY: all clean  # Объявляем all и clean служебными целями, а не именами файлов.
