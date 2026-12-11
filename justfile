dev:
    gcc main.c -o pkger

build:
    gcc main.c -o pkger -Wall -Wextra -Wpedantic -Werror -Wconversion -Wformat=2 -Wnull-dereference -fanalyzer
