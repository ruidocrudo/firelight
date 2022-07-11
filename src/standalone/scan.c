// build statically to run anywhere:
//      cc -static scan.c -o scan
// to run on a 32bit machine:
//      cc -static -m32 scan.c -o scan
// to cross compile for arm64:
//      aarch64-linux-gnu-gcc -static scan.c -o scan
// or for openwrt:
//      mips-openwrt-linux-gcc -static scan.c -o scan

#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

int writeSanitized(FILE *out, const char *str)
{
    size_t i;
    size_t len = strlen(str);
    int isPlain = 1;

    // Optimize a bit, fast path is no special characters
    for (i=0; i<len; i++) {
        if (str[i] >= ' ' && str[i] <= '~' && str[i] != '%') {
            continue;
        }
        isPlain = 0;
        break;
    }
    if (isPlain) {
        if (fputs(str, out) == EOF) {
            perror("Writing failed");
            return 0;
        }
        return 1;
    }

    for (i=0; i<len; i++) {
        if (str[i] >= ' ' && str[i] <= '~' && str[i] != '%') {
            fputc(str[i], out);
            continue;
        }
        fprintf(out, "%%%02hhx", str[i]);
    }

    return 1;
}

int writeFile(FILE *out, const char *name, size_t size, unsigned long long modified)
{
    fprintf(out, "%zd\t%llu\t", size, modified);
    if (!writeSanitized(out, name)) {
        return 0;
    }
    fputc('\n', out);
    return 1;
}

int scanDir(FILE *out, const char *in_path)
{
    char *base = strrchr(in_path, '/');
    fputc('>', out);
    if (base) {
        writeSanitized(out, base + 1);
    } else {
        writeSanitized(out, in_path);
    }
    fputc('\n', out);

    struct stat statbuf;
    struct dirent *ent;

    DIR *dir = opendir(in_path);

    const size_t inPathLen = strlen(in_path);

    // PATH_MAX might easily exceed stack frame size,
    // so allocate it on the heap
    char *new_path = calloc(PATH_MAX, 1);

    int ret = 1;
    while((ent = readdir(dir))) {
        // Check for . and ..
        if (ent->d_name[0] == '.') {
            if (ent->d_name[1] == '\0') {
                continue;
            }
            if (ent->d_name[1] == '.' && ent->d_name[2] == '\0') {
                continue;
            }
        }

        if (inPathLen + strlen(ent->d_name) + 10 >= PATH_MAX) {
            fprintf(stderr, "Too long path, %s in path %s\n", ent->d_name, in_path);
            ret = 0;
            break;
        }
        if (snprintf(new_path, PATH_MAX, "%s/%s", in_path, ent->d_name) >= PATH_MAX) {
            fprintf(stderr, "Too long path, %s in path %s\n", ent->d_name, in_path);
            ret = 0;
            break;
        }

        if (lstat(new_path, &statbuf) == -1) {
            perror(new_path);
            continue;
        }

        if (S_ISLNK(statbuf.st_mode) ||
                S_ISCHR(statbuf.st_mode) ||
                S_ISBLK(statbuf.st_mode) ||
                S_ISFIFO(statbuf.st_mode)||
                S_ISSOCK(statbuf.st_mode)) {
            continue;
        }

        const size_t size = statbuf.st_blocks * S_BLKSIZE;

        if (S_ISREG(statbuf.st_mode)) {
            if (!writeFile(out, ent->d_name, size, statbuf.st_mtime > statbuf.st_ctime ? statbuf.st_mtime : statbuf.st_ctime)) {
                ret = 0;
                break;
            }
            continue;
        }

        if (S_ISDIR(statbuf.st_mode)) {
            if (!scanDir(out, new_path)) {
                ret = 0;
                break;
            }
        }
    }

    closedir(dir);
    free(new_path);
    fputs("<\n", out);

    return ret;
}
void printUsage(const char *app)
{
    printf("Usage: %s (path)\n", app);
    puts("It will generate a results.tsv file that can be imported in Filelight");
}

int main(int argc, char *argv[])
{
    printf("%d\n", argc);
    if (argc != 2) {
        printUsage(argv[0]);
        return 1;
    }
    char *path = argv[1];
    if (strlen(path) <= 0 || access(path, F_OK) != 0) {
        printUsage(argv[0]);
        return 1;
    }
    FILE *out = fopen("results.tsv", "w+");
    if (!out) {
        perror("Failed to open output");
        return 2;
    }
    if (path[strlen(path) - 1] == '/') {
        path[strlen(path) - 1] = '\0';
    }

    printf("Scanning %s...\n", path);

    scanDir(out, path);

    fclose(out);

    return 0;
}
