#include "romtool.h"
#include "sha1.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define HEADER    16u           /* iNES */
#define TRAILER   64u           /* tells the core about the tall picture */
#define VIEW_W    256u
#define VIEW_H    344u
#define PATH_SIZE 1024

uint8_t *romtool_read(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);
    uint8_t *data = size > 0 ? malloc((size_t)size) : NULL;
    if (data && fread(data, 1, (size_t)size, f) != (size_t)size) { free(data); data = NULL; }
    fclose(f);
    if (data) *len = (size_t)size;
    return data;
}

static bool write_file(const char *path, const uint8_t *data, size_t len) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, len, f) == len;
    return fclose(f) == 0 && ok;
}

bool romtool_is_game(const romtool_t *t, const uint8_t *file, size_t len, char *sha1_hex) {
    size_t prg = t->banks * ROM_BANK;
    uint8_t digest[20];
    sha1_hex[0] = 0;
    if (len < HEADER + prg || memcmp(file, "NES\x1A", 4) != 0) return false;
    ww_sha1(file + HEADER, prg, digest);
    ww_sha1_hex(digest, sha1_hex);
    return strcmp(sha1_hex, t->sha1) == 0;
}

static bool is_upright(const romtool_t *t, const uint8_t *file, size_t len) {
    size_t end = HEADER + t->new_banks * ROM_BANK;
    return len == end + TRAILER && memcmp(file + end, "NESV", 4) == 0;
}

/* The file name's place in a path */
static size_t name_start(const char *path) {
    size_t n = strlen(path);
#ifdef _WIN32
    while (n && !strchr("/\\:", path[n - 1])) n--;
#else
    while (n && path[n - 1] != '/') n--;
#endif
    return n;
}

/* "folder/Game.nes" -> "folder/Game (Vert).nes" */
static void upright_name(const char *path, char *out, size_t size) {
    const char *dot = strrchr(path + name_start(path), '.');
    int stem = (int)(dot ? (size_t)(dot - path) : strlen(path));
    snprintf(out, size, "%.*s (Vert).nes", stem, path);
}

static bool has_nes_ending(const char *name) {
    size_t n = strlen(name);
    return n > 4 && (!strcmp(name + n - 4, ".nes") || !strcmp(name + n - 4, ".NES"));
}

/* Looks for the game among the .nes files in the program's own folder. */
static bool find_game(const romtool_t *t, const char *self, char *found, size_t size) {
    char folder[PATH_SIZE], sha1_hex[41];
    int n = (int)name_start(self);
    snprintf(folder, sizeof folder, "%.*s", n ? n : 2, n ? self : "./");
    DIR *d = opendir(folder);
    if (!d) return false;
    bool ok = false;
    for (struct dirent *e; !ok && (e = readdir(d)); ) {
        if (e->d_name[0] == '.' || !has_nes_ending(e->d_name)) continue;
        if (snprintf(found, size, "%s%s", folder, e->d_name) >= (int)size) continue;
        size_t len = 0;
        uint8_t *file = romtool_read(found, &len);
        ok = file && romtool_is_game(t, file, len, sha1_hex);
        free(file);
    }
    closedir(d);
    return ok;
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void write_trailer(const romtool_t *t, uint8_t *p, const uint8_t *game_sha1) {
    memset(p, 0, TRAILER);
    memcpy(p, "NESV", 4);
    p[4] = 3;                   /* version */
    p[5] = 3;
    put16(p + 6, VIEW_W);
    put16(p + 8, VIEW_H);
    put16(p + 10, t->lines_above);
    put16(p + 12, t->lines_below);
    size_t n = strlen(t->id);
    memcpy(p + 16, t->id, n < 32 ? n : 32);
    memcpy(p + 48, game_sha1, 16);
}

/* Builds the new file from the checked game. NULL if that fails. */
static uint8_t *build(const romtool_t *t, const uint8_t *game, size_t *len) {
    size_t prg = t->banks * ROM_BANK, new_prg = t->new_banks * ROM_BANK;
    uint8_t digest[20];
    *len = HEADER + new_prg + TRAILER;
    uint8_t *out = malloc(*len);
    if (!out) return NULL;
    memset(out, 0xFF, *len);
    memcpy(out, game, HEADER + prg);
    out[4] = (uint8_t)(t->new_banks * 2);   /* the header counts in 16 KB */
    if (!t->convert(out + HEADER)) { free(out); return NULL; }
    ww_sha1(game + HEADER, prg, digest);
    write_trailer(t, out + HEADER + new_prg, digest);
    return out;
}

static int convert_file(const romtool_t *t, const char *in, const char *out) {
    char sha1_hex[41];
    size_t len = 0, new_len = 0;
    uint8_t *game = romtool_read(in, &len), *made = NULL;
    int result = 1;

    if (!game)
        fprintf(stderr, "Can't read %s\n", in);
    else if (len > 4 && !memcmp(game, "PK\x03\x04", 4))
        fprintf(stderr, "This is a zip file. Unzip it first and use the .nes file inside.\n");
    else if (is_upright(t, game, len))
        fprintf(stderr, "This file is already the upright version. Use the original game file.\n");
    else if (!romtool_is_game(t, game, len, sha1_hex)) {
        fprintf(stderr, "This is not the game file this program needs:\n  %s\n"
                        "  (SHA-1 without the 16-byte header: %s)\n", t->wanted, t->sha1);
        if (sha1_hex[0]) fprintf(stderr, "  (this file has:                    %s)\n", sha1_hex);
    } else if (!(made = build(t, game, &new_len)))
        fprintf(stderr, "The game could not be changed. Please report this.\n");
    else if (!write_file(out, made, new_len))
        fprintf(stderr, "Can't write %s\n", out);
    else {
        printf("Found the game: %s\nDone. The upright game is:\n  %s\n", in, out);
        result = 0;
    }
    free(game);
    free(made);
    return result;
}

static int run(const romtool_t *t, int argc, char **argv) {
    char in[PATH_SIZE], out[PATH_SIZE + 16];
    printf("%s %s - %s\n\n", t->program, t->version, t->title);
    if (argc > 3 || (argc > 1 && argv[1][0] == '-')) {
        printf("Usage: %s [game.nes [upright.nes]]\n"
               "Without a file name it looks for the game in its own folder.\n", t->program);
        return argc > 3 ? 2 : 0;
    }
    if (argc < 2 && !find_game(t, argv[0], in, sizeof in)) {
        fprintf(stderr, "No game found. Put this file in the same folder as this program and start it\n"
                        "again, or drop the file on it:\n  %s\n", t->wanted);
        return 2;
    }
    const char *path = argc > 1 ? argv[1] : in;
    upright_name(path, out, sizeof out);
    return convert_file(t, path, argc > 2 ? argv[2] : out);
}

int romtool_main(const romtool_t *t, int argc, char **argv) {
    int result = run(t, argc, argv);
#ifdef _WIN32
    DWORD others[2];
    if (GetConsoleProcessList(others, 2) == 1) {    /* double-clicked: keep the window open */
        printf("\nPress Enter to close.");
        fflush(stdout);
        getchar();
    }
#endif
    return result;
}
