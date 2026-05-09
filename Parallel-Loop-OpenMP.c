#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>

#define HASH_TABLE_SIZE 100003
#define MAX_TITLE_LEN 512
#define TOP_N 10

typedef struct PageViewEntry {
    char *page_title;
    long long view_count;
    struct PageViewEntry *next;
} PageViewEntry;

PageViewEntry *hash_table[HASH_TABLE_SIZE] = {NULL};
omp_lock_t locks[HASH_TABLE_SIZE];  // قفل لكل index

// =========================
// Hash Function
// =========================
unsigned int hash_page(const char *title) {
    unsigned long value = 5381;
    for (unsigned int i = 0; title[i] != '\0'; i++)
        value = (value << 5) + value + (unsigned char)title[i];
    return (unsigned int)(value % HASH_TABLE_SIZE);
}

// =========================
// Initialize Locks
// =========================
void init_locks() {
    for (int i = 0; i < HASH_TABLE_SIZE; i++)
        omp_init_lock(&locks[i]);
}

// =========================
// Destroy Locks
// =========================
void destroy_locks() {
    for (int i = 0; i < HASH_TABLE_SIZE; i++)
        omp_destroy_lock(&locks[i]);
}

// =========================
// Add / Update (Fine-Grained Locks + Atomic)
// =========================
void add_page_view_lock(const char *title, long long views) {
    unsigned int index = hash_page(title);
    PageViewEntry *current = hash_table[index];

    // Fast path: check outside lock
    while (current != NULL) {
        if (strcmp(current->page_title, title) == 0) {
            #pragma omp atomic
            current->view_count += views;
            return;
        }
        current = current->next;
    }

    // Safe insertion with lock
    omp_set_lock(&locks[index]);

    current = hash_table[index];
    while (current != NULL) {
        if (strcmp(current->page_title, title) == 0) {
            current->view_count += views;  // safe inside lock
            omp_unset_lock(&locks[index]);
            return;
        }
        current = current->next;
    }

    PageViewEntry *new_entry = malloc(sizeof(PageViewEntry));
    if (!new_entry) {
        fprintf(stderr, "Memory allocation failed!\n");
        omp_unset_lock(&locks[index]);
        return;
    }

    new_entry->page_title = strdup(title);
    new_entry->view_count = views;
    new_entry->next = hash_table[index];
    hash_table[index] = new_entry;

    omp_unset_lock(&locks[index]);
}

// =========================
// Parallel File Processing
// =========================
int process_file_parallel(const char *filename, long long *total_views) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Error opening file");
        return 1;
    }

    char **lines = NULL;
    size_t line_count = 0, cap = 0;
    char buffer[4096];

    // Load file into memory
    while (fgets(buffer, sizeof(buffer), file)) {
        if (line_count >= cap) {
            cap = cap ? cap * 2 : 4096;
            lines = realloc(lines, cap * sizeof(char *));
        }
        lines[line_count++] = strdup(buffer);
    }
    fclose(file);

    long long sum = 0;

    // Parallel processing
    #pragma omp parallel for reduction(+:sum) schedule(runtime)
    for (size_t i = 0; i < line_count; i++) {
        char domain[64], page[MAX_TITLE_LEN];
        long long views;

        if (sscanf(lines[i], "%63s %511s %lld", domain, page, &views) == 3 && views > 0) {
            add_page_view_lock(page, views);
            sum += views;
        }

        free(lines[i]);
    }

    free(lines);
    *total_views = sum;
    return 0;
}

// =========================
// Sorting (Top N)
// =========================
int compare_entries(const void *a, const void *b) {
    const PageViewEntry *A = *(const PageViewEntry **)a;
    const PageViewEntry *B = *(const PageViewEntry **)b;

    if (B->view_count > A->view_count) return 1;
    if (B->view_count < A->view_count) return -1;
    return 0;
}

void print_top_pages(int top_n) {
    int total_entries = 0;

    for (int i = 0; i < HASH_TABLE_SIZE; i++)
        for (PageViewEntry *cur = hash_table[i]; cur; cur = cur->next)
            total_entries++;

    PageViewEntry **arr = malloc(total_entries * sizeof(PageViewEntry *));
    int k = 0;

    for (int i = 0; i < HASH_TABLE_SIZE; i++)
        for (PageViewEntry *cur = hash_table[i]; cur; cur = cur->next)
            arr[k++] = cur;

    qsort(arr, total_entries, sizeof(PageViewEntry *), compare_entries);

    printf("\n--- Top %d Pages ---\n", top_n);
    for (int i = 0; i < top_n && i < total_entries; i++)
        printf("%d. %s : %lld views\n",
               i + 1, arr[i]->page_title, arr[i]->view_count);

    free(arr);
}

// =========================
// Free Memory
// =========================
void free_hash_table() {
    for (int i = 0; i < HASH_TABLE_SIZE; i++) {
        PageViewEntry *cur = hash_table[i];
        while (cur) {
            PageViewEntry *tmp = cur;
            cur = cur->next;
            free(tmp->page_title);
            free(tmp);
        }
    }
}

// =========================
// MAIN
// =========================
int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <data_file>\n", argv[0]);
        return 1;
    }

    printf("Using %d threads\n", omp_get_max_threads());
    printf("OMP_SCHEDULE = %s\n", getenv("OMP_SCHEDULE"));

    init_locks();  // initialize all locks

    double start = omp_get_wtime();
    long long total_views = 0;

    if (process_file_parallel(argv[1], &total_views) == 0) {
        double end = omp_get_wtime();

        print_top_pages(TOP_N);

        printf("\nParallel Runtime = %.6f seconds\n", end - start);
    }

    free_hash_table();
    destroy_locks();  // destroy all locks
    return 0;
}