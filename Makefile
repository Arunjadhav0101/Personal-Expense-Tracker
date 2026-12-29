CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude
LDFLAGS := -lm

SRCS    := main.c income.c expense.c transaction.c reports.c budget.c
OBJS    := $(SRCS:.c=.o)

ifeq ($(OS),Windows_NT)
    TARGET := expense_tracker.exe
    RM     := del /Q
    CLEAN_OBJS := $(subst /,\,$(OBJS))
else
    TARGET := expense_tracker
    RM     := rm -f
    CLEAN_OBJS := $(OBJS)
endif

.PHONY: all clean run rebuild

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

%.o: %.c include/tracker.h
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

rebuild: clean all

clean:
	-$(RM) $(CLEAN_OBJS) $(TARGET)
