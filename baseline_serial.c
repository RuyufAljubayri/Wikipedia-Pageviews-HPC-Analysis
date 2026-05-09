#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <omp.h>
#define HASH_TABLE_SIZE 100003
#define MAX_TITLE_LEN 256
#define TOP_N 10

typedef struct PageViewEntry {
    char *page_title;
    long long view_count;
    struct PageViewEntry *next;
} PageViewEntry;

PageViewEntry *hash_table[HASH_TABLE_SIZE] = {NULL};

// =========================
// Hash Function
// =========================
unsigned int hash_page(const char *title) {
    unsigned long value = 5381;
    for (unsigned int i = 0; title[i] != '\0'; i++)
        value = (value << 5) + value + (unsigned char)title[i];
    return (unsigned int)(value % HASH_TABLE_SIZE);
}


// إدراج أو تحديث الصفحة
void add_page_view(const char *title, long long views) {
    unsigned int index = hash_page(title);
    PageViewEntry *current = hash_table[index];

    while (current != NULL) {
        if (strcmp(current->page_title, title) == 0) {
            current->view_count += views;
            return;
        }
        current = current->next;
    }

    PageViewEntry *new_entry = malloc(sizeof(PageViewEntry));
    if (!new_entry) return;

    new_entry->page_title = strdup(title);
    if (!new_entry->page_title) {
        free(new_entry);
        return;
    }

    new_entry->view_count = views;
    new_entry->next = hash_table[index];
    hash_table[index] = new_entry;
}

// =========================
// Sorting (Top N)
// =========================
int compare_entries(const void *a, const void *b) {
    const PageViewEntry *A = *(PageViewEntry **)a;
    const PageViewEntry *B = *(PageViewEntry **)b;

    if (A->view_count < B->view_count) return 1;
    if (A->view_count > B->view_count) return -1;
    return 0;
}


void print_top_pages(int top_n) {
    int total = 0;

    for (int i = 0; i < HASH_TABLE_SIZE; i++) {
        PageViewEntry *cur = hash_table[i];
        while (cur) {
            total++;
            cur = cur->next;
        }
    }

    PageViewEntry **arr = malloc(total * sizeof(PageViewEntry *));
    if (!arr) return;

    int k = 0;
    for (int i = 0; i < HASH_TABLE_SIZE; i++) {
        PageViewEntry *cur = hash_table[i];
        while (cur) {
            arr[k++] = cur;
            cur = cur->next;
        }
    }

    qsort(arr, total, sizeof(PageViewEntry *), compare_entries);

    printf("\n--- Top %d Pages ---\n", top_n);
    for (int i = 0; i < top_n && i < total; i++) {
        printf("%d. %s : %lld views\n",
               i + 1, arr[i]->page_title, arr[i]->view_count);
    }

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
        printf("Usage: %s <data_file>\n", argv[0]);
        return 1;
    }

    double start = omp_get_wtime();   /// Start Time 

    FILE *file = fopen(argv[1], "r");
    if (!file) {
        perror("Error opening file");
        return 1;
    }

    char line[2048];
    char domain[32], page[MAX_TITLE_LEN];
    long long views;

    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%31s %255s %lld", domain, page, &views) == 3) {
            if (views > 0)
                add_page_view(page, views);
        }
    }

    fclose(file);

    print_top_pages(TOP_N);

    double end = omp_get_wtime();     // End Time 
    printf("\nSerial Runtime: %.6f seconds\n", end - start);

    free_hash_table();

    return 0;
}