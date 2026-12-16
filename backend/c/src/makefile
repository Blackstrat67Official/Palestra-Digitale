# Compilatore e flag di base
CC = gcc
CFLAGS = -Wall -Wextra -I.

# Riconoscimento automatico del Sistema Operativo
ifeq ($(OS),Windows_NT)
    TARGET = server.exe
    LDFLAGS = -L. -lws2_32
    CLEAN_CMD = del /S /Q *.o server.exe 2>nul || true
else
    TARGET = server
    LDFLAGS = -lpthread -ldl 
    CLEAN_CMD = rm -f $(OBJS) $(TARGET)
endif

# Lista aggiornata dei file sorgente del progetto
SRCS = main.c \
       lib/terminal/sql.c \
       lib/endpoints/ping.c \
       lib/endpoints/users.c \
       lib/utils/json.c \
       lib/utils/general.c \
       sqlite3.c \
       cJSON.c

# Trasforma la lista di file .c in file oggetto .o
OBJS = $(SRCS:.c=.o)

# Regola principale
all: $(TARGET)

# Regola per creare l'eseguibile finale
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

# Regola per compilare ogni singolo file .c
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Regola per fare pulizia
clean:
	$(CLEAN_CMD)