#define _DEFAULT_SOURCE
#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>
#include <sys/types.h>

#define BUF_SIZE 65536

static dev_t skip_dev;
static ino_t skip_ino;
static int skip_set = 0;

static int skip_dots(const struct dirent *e)
{
    return strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0;
}

static void join_path(char *out, size_t size, const char *dir, const char *name)
{
    size_t len = strlen(dir);
    if (len > 0 && dir[len - 1] == '/')
        snprintf(out, size, "%s%s", dir, name);
    else
        snprintf(out, size, "%s/%s", dir, name);
}

static void print_size(long long bytes)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = (double)bytes;
    int i = 0;
    while (value >= 1024.0 && i < 4) {
        value /= 1024.0;
        i++;
    }
    if (i == 0)
        printf("%lld %s", bytes, units[i]);
    else
        printf("%.1f %s", value, units[i]);
}

static void tree_walk(const char *path, const char *prefix, long *dirs, long *files)
{
    struct dirent **list;
    int n = scandir(path, &list, skip_dots, alphasort);
    if (n < 0) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return;
    }
    for (int i = 0; i < n; i++) {
        int last = (i == n - 1);
        char full[PATH_MAX];
        struct stat st;
        join_path(full, sizeof full, path, list[i]->d_name);
        printf("%s%s%s", prefix, last ? "└── " : "├── ", list[i]->d_name);
        if (lstat(full, &st) == -1) {
            printf(" [xato: %s]\n", strerror(errno));
        } else if (S_ISDIR(st.st_mode)) {
            char next[PATH_MAX];
            printf("/\n");
            (*dirs)++;
            snprintf(next, sizeof next, "%s%s", prefix, last ? "    " : "│   ");
            tree_walk(full, next, dirs, files);
        } else if (S_ISLNK(st.st_mode)) {
            char target[PATH_MAX];
            ssize_t len = readlink(full, target, sizeof target - 1);
            if (len >= 0) {
                target[len] = '\0';
                printf(" -> %s\n", target);
            } else {
                printf(" -> ?\n");
            }
            (*files)++;
        } else {
            printf(" (");
            print_size((long long)st.st_size);
            printf(")\n");
            (*files)++;
        }
        free(list[i]);
    }
    free(list);
}

static int cmd_tree(const char *path)
{
    struct stat st;
    long dirs = 0, files = 0;
    if (stat(path, &st) == -1) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 1;
    }
    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "%s: katalog emas\n", path);
        return 1;
    }
    printf("%s\n", path);
    tree_walk(path, "", &dirs, &files);
    printf("\n%ld ta katalog, %ld ta fayl\n", dirs, files);
    return 0;
}

static long long du_walk(const char *path)
{
    struct stat st;
    long long total;
    if (lstat(path, &st) == -1) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 0;
    }
    total = (long long)st.st_size;
    if (S_ISDIR(st.st_mode)) {
        DIR *d = opendir(path);
        struct dirent *e;
        if (d == NULL) {
            fprintf(stderr, "%s: %s\n", path, strerror(errno));
        } else {
            while ((e = readdir(d)) != NULL) {
                char full[PATH_MAX];
                if (!skip_dots(e))
                    continue;
                join_path(full, sizeof full, path, e->d_name);
                total += du_walk(full);
            }
            closedir(d);
        }
        printf("%12lld  ", total);
        printf("%s\n", path);
    }
    return total;
}

static int cmd_du(const char *path)
{
    struct stat st;
    long long total;
    if (lstat(path, &st) == -1) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 1;
    }
    total = du_walk(path);
    if (!S_ISDIR(st.st_mode))
        printf("%12lld  %s\n", total, path);
    printf("Jami: ");
    print_size(total);
    printf(" (%lld bayt)\n", total);
    return 0;
}

static void find_walk(const char *path, const char *pattern, long *found)
{
    DIR *d = opendir(path);
    struct dirent *e;
    if (d == NULL) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return;
    }
    while ((e = readdir(d)) != NULL) {
        char full[PATH_MAX];
        struct stat st;
        if (!skip_dots(e))
            continue;
        join_path(full, sizeof full, path, e->d_name);
        if (strstr(e->d_name, pattern) != NULL) {
            printf("%s\n", full);
            (*found)++;
        }
        if (lstat(full, &st) == 0 && S_ISDIR(st.st_mode))
            find_walk(full, pattern, found);
    }
    closedir(d);
}

static int cmd_find(const char *path, const char *pattern)
{
    struct stat st;
    long found = 0;
    if (stat(path, &st) == -1) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return 1;
    }
    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "%s: katalog emas\n", path);
        return 1;
    }
    find_walk(path, pattern, &found);
    printf("\nTopildi: %ld ta\n", found);
    return found > 0 ? 0 : 2;
}

static int copy_file(const char *src, const char *dst, mode_t mode, long long *bytes)
{
    int in = open(src, O_RDONLY);
    int out;
    char *buf;
    ssize_t r;
    int status = 0;
    if (in == -1) {
        fprintf(stderr, "%s: %s\n", src, strerror(errno));
        return -1;
    }
    out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, mode & 0777);
    if (out == -1) {
        fprintf(stderr, "%s: %s\n", dst, strerror(errno));
        close(in);
        return -1;
    }
    buf = malloc(BUF_SIZE);
    if (buf == NULL) {
        close(in);
        close(out);
        return -1;
    }
    while ((r = read(in, buf, BUF_SIZE)) > 0) {
        ssize_t off = 0;
        while (off < r) {
            ssize_t w = write(out, buf + off, (size_t)(r - off));
            if (w == -1) {
                if (errno == EINTR)
                    continue;
                fprintf(stderr, "%s: %s\n", dst, strerror(errno));
                status = -1;
                goto done;
            }
            off += w;
        }
        *bytes += r;
    }
    if (r == -1) {
        fprintf(stderr, "%s: %s\n", src, strerror(errno));
        status = -1;
    }
done:
    free(buf);
    close(in);
    close(out);
    return status;
}

static int copy_tree(const char *src, const char *dst, long *files, long *dirs,
                     long long *bytes)
{
    struct stat st;
    int status = 0;
    if (lstat(src, &st) == -1) {
        fprintf(stderr, "%s: %s\n", src, strerror(errno));
        return -1;
    }
    if (skip_set && st.st_dev == skip_dev && st.st_ino == skip_ino)
        return 0;
    if (S_ISLNK(st.st_mode)) {
        char target[PATH_MAX];
        ssize_t len = readlink(src, target, sizeof target - 1);
        if (len == -1) {
            fprintf(stderr, "%s: %s\n", src, strerror(errno));
            return -1;
        }
        target[len] = '\0';
        if (symlink(target, dst) == -1) {
            fprintf(stderr, "%s: %s\n", dst, strerror(errno));
            return -1;
        }
        (*files)++;
        return 0;
    }
    if (S_ISDIR(st.st_mode)) {
        DIR *d;
        struct dirent *e;
        struct stat dst_st;
        if (mkdir(dst, (st.st_mode & 0777) | 0700) == -1 && errno != EEXIST) {
            fprintf(stderr, "%s: %s\n", dst, strerror(errno));
            return -1;
        }
        if (!skip_set && stat(dst, &dst_st) == 0) {
            skip_dev = dst_st.st_dev;
            skip_ino = dst_st.st_ino;
            skip_set = 1;
        }
        (*dirs)++;
        d = opendir(src);
        if (d == NULL) {
            fprintf(stderr, "%s: %s\n", src, strerror(errno));
            return -1;
        }
        while ((e = readdir(d)) != NULL) {
            char s[PATH_MAX], t[PATH_MAX];
            if (!skip_dots(e))
                continue;
            join_path(s, sizeof s, src, e->d_name);
            join_path(t, sizeof t, dst, e->d_name);
            if (copy_tree(s, t, files, dirs, bytes) == -1)
                status = -1;
        }
        closedir(d);
        chmod(dst, st.st_mode & 07777);
        return status;
    }
    if (S_ISREG(st.st_mode)) {
        if (copy_file(src, dst, st.st_mode, bytes) == -1)
            return -1;
        (*files)++;
        return 0;
    }
    fprintf(stderr, "%s: qo'llab-quvvatlanmaydigan fayl turi\n", src);
    return -1;
}

static int cmd_copy(const char *src, const char *dst)
{
    long files = 0, dirs = 0;
    long long bytes = 0;
    struct stat st;
    int rc;
    if (lstat(src, &st) == -1) {
        fprintf(stderr, "%s: %s\n", src, strerror(errno));
        return 1;
    }
    if (access(dst, F_OK) == 0) {
        fprintf(stderr, "%s: allaqachon mavjud\n", dst);
        return 1;
    }
    rc = copy_tree(src, dst, &files, &dirs, &bytes);
    printf("Nusxalandi: %ld ta fayl, %ld ta katalog, ", files, dirs);
    print_size(bytes);
    printf("\n");
    return rc == 0 ? 0 : 1;
}

static void usage(const char *prog)
{
    fprintf(stderr,
            "Foydalanish:\n"
            "  %s tree [katalog]\n"
            "  %s du [yo'l]\n"
            "  %s find <katalog> <nom>\n"
            "  %s copy <manba> <maqsad>\n",
            prog, prog, prog, prog);
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "tree") == 0 && argc <= 3)
        return cmd_tree(argc == 3 ? argv[2] : ".");
    if (strcmp(argv[1], "du") == 0 && argc <= 3)
        return cmd_du(argc == 3 ? argv[2] : ".");
    if (strcmp(argv[1], "find") == 0 && argc == 4)
        return cmd_find(argv[2], argv[3]);
    if (strcmp(argv[1], "copy") == 0 && argc == 4)
        return cmd_copy(argv[2], argv[3]);
    usage(argv[0]);
    return 1;
}
