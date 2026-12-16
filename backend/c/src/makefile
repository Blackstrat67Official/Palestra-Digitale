# Compilatore e flag di base
CC = gcc
CFLAGS = -Wall -Wextra -O2 -I.

# Riconoscimento automatico del Sistema Operativo
ifeq ($(OS),Windows_NT)
    TARGET = server.exe
    LDFLAGS = -L. -lws2_32
    CLEAN_CMD = del /S /Q *.o server.exe 2>nul || true
else
    TARGET = server
    LDFLAGS = -lpthread -ldl -lm
    CLEAN_CMD = rm -f $(OBJS) $(TARGET)
endif

# Sorgenti del progetto: main.c + tutti i .c dentro lib/ + librerie esterne
SRCS = main.c \
       $(wildcard lib/*/*.c) \
       sqlite3.c \
       cJSON.c

# Trasforma la lista di file .c in file oggetto .o
OBJS = $(SRCS:.c=.o)

# Regola principale
all: $(TARGET)

# Regola per creare l'eseguibile finale
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

# sqlite3.c e' enorme e genera molti warning che non ci riguardano: lo compiliamo a parte
sqlite3.o: sqlite3.c
	$(CC) -O2 -I. -c $< -o $@

# Regola per compilare ogni singolo file .c
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Regola per fare pulizia
clean:
	$(CLEAN_CMD)

.PHONY: all clean
