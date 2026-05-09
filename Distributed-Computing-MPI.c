#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HASH_TABLE_SIZE 100003
#define MAX_TITLE_LEN 256
#define TOP_N 10
#define TAG_DATA 100
#define TAG_TERMINATE 101

// 1. Linked List Data Structure (Local Hash Map)
typedef struct Entry {
    char *title;
    long long views;
    struct Entry *next;
} Entry;

// 2. Structure for MPI Data Transfer (Fixed size without pointers)
typedef struct {
    char title[MAX_TITLE_LEN];
    long long views;
} TransferEntry;

// Local Hash Table (Global variable)
Entry *local_table[HASH_TABLE_SIZE] = { NULL };

// Hash Function
unsigned int simple_hash(const char *key) {
    unsigned long h = 5381;
    for (int i = 0; key[i] != '\0'; ++i)
        h = ((h << 5) + h) + (unsigned char)key[i];
    return (unsigned int)(h % HASH_TABLE_SIZE);
}

// Function to add or increment views
void add_or_inc(const char *title, long long views) {
    unsigned int idx = simple_hash(title);
    Entry *entry = local_table[idx];

    while (entry) {
        if (strcmp(entry->title, title) == 0) {
            entry->views += views;
            return;
        }
        entry = entry->next;
    }

    Entry *new_entry = (Entry *)malloc(sizeof(Entry));
    new_entry->title = strdup(title);
    new_entry->views = views;
    new_entry->next = local_table[idx];
    local_table[idx] = new_entry;
}

// Comparison function for sorting
int cmp_entries(const void *a, const void *b) {
    const TransferEntry *A = (const TransferEntry *)a;
    const TransferEntry *B = (const TransferEntry *)b;
    if (B->views > A->views) return 1;
    if (B->views < A->views) return -1;
    return 0;
}

// Free memory
void free_table() {
    for (int i = 0; i < HASH_TABLE_SIZE; ++i) {
        Entry *cur = local_table[i];
        while (cur) {
            Entry *tmp = cur;
            cur = cur->next;
            free(tmp->title);
            free(tmp);
        }
        local_table[i] = NULL;
    }
}

int main(int argc, char *argv[]) {
    MPI_Init(&argc, &argv);
    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (argc != 2) {
        if (rank == 0) fprintf(stderr, "Usage: %s <data_file>\n", argv[0]);
        MPI_Finalize();
        return 1;
    }

    double total_start, total_end;
    double comp_start, comp_end;
    double comm_start, comm_end;
    
    long long local_total_views = 0;
    long long global_total_views = 0;

    // -------------------------------------------------------
    // 1. Proper Measurement: Barrier before starting timer
    // -------------------------------------------------------
    MPI_Barrier(MPI_COMM_WORLD);
    total_start = MPI_Wtime();

    // === Computation & Distribution Phase ===
    comp_start = MPI_Wtime();

    // Temporary structure for data exchange
    TransferEntry temp_entry;
    
    if (rank == 0) {
        // Rank 0 Role: Reading, Local Processing, and Sending
        FILE *f = fopen(argv[1], "r");
        if (!f) {
            fprintf(stderr, "Rank 0: Error opening file %s\n", argv[1]);
            // Send termination signal to all processes if file open fails
            temp_entry.views = -1; // -1 indicates error/no data
            for (int i = 1; i < size; i++) {
                MPI_Send(&temp_entry, sizeof(TransferEntry), MPI_BYTE, i, TAG_TERMINATE, MPI_COMM_WORLD);
            }
            MPI_Finalize();
            return 1;
        }

        char line[1024];
        char title[MAX_TITLE_LEN];
        long long views;
        
        while (fgets(line, sizeof(line), f)) {
            char domain[32];
            if (sscanf(line, "%s %s %lld", domain, title, &views) == 3) {
                
                // 1. Calculate Owner Process
                unsigned int owner = simple_hash(title) % size;
                
                // 2. Pack data into fixed structure
                strncpy(temp_entry.title, title, MAX_TITLE_LEN-1);
                temp_entry.title[MAX_TITLE_LEN-1] = '\0';
                temp_entry.views = views;

                if (owner == 0) {
                    // Local processing for Rank 0
                    add_or_inc(title, views);
                    local_total_views += views;
                } else {
                    // Send data directly to owner process
                    MPI_Send(&temp_entry, sizeof(TransferEntry), MPI_BYTE, owner, TAG_DATA, MPI_COMM_WORLD);
                }
            }
        }
        fclose(f);
        
        // 3. Send termination signal to all other processes
        temp_entry.views = -2; // -2 is the termination signal
        for (int i = 1; i < size; i++) {
            // Send empty message with specific tag
            MPI_Send(&temp_entry, sizeof(TransferEntry), MPI_BYTE, i, TAG_TERMINATE, MPI_COMM_WORLD);
        }
    }
    
    if (rank != 0 || size > 1) { 
        // Receiving Logic:
        // Rank 0 has finished sending. Processes 1 to N-1 listen for packets.
        
        if (rank != 0) {
            while (1) {
                MPI_Status status;
                // Receive data from Rank 0 (Source)
                MPI_Recv(&temp_entry, sizeof(TransferEntry), MPI_BYTE, 0, MPI_ANY_TAG, MPI_COMM_WORLD, &status);
                
                if (status.MPI_TAG == TAG_TERMINATE) {
                    // Received termination signal
                    break;
                }
                
                // Local processing
                add_or_inc(temp_entry.title, temp_entry.views);
                local_total_views += temp_entry.views;
            }
        }
    }
    
    // Wait for all processes to finish processing
    MPI_Barrier(MPI_COMM_WORLD);

    // Prepare local results for sending
    int count = 0;
    for(int i=0; i<HASH_TABLE_SIZE; i++) {
        Entry *cur = local_table[i];
        while(cur) { count++; cur = cur->next; }
    }

    TransferEntry *local_results = malloc(count * sizeof(TransferEntry));
    int idx = 0;
    for(int i=0; i<HASH_TABLE_SIZE; i++) {
        Entry *cur = local_table[i];
        while(cur) {
            strncpy(local_results[idx].title, cur->title, MAX_TITLE_LEN-1);
            local_results[idx].title[MAX_TITLE_LEN-1] = '\0';
            local_results[idx].views = cur->views;
            idx++;
            cur = cur->next;
        }
    }

    qsort(local_results, count, sizeof(TransferEntry), cmp_entries);

    TransferEntry top_10_local[TOP_N];
    int send_count = (count < TOP_N) ? count : TOP_N;
    
    for(int i=0; i<TOP_N; i++) {
        if(i < send_count) top_10_local[i] = local_results[i];
        else { top_10_local[i].views = -1; strcpy(top_10_local[i].title, ""); }
    }
    free(local_results);

    comp_end = MPI_Wtime();

    // === Communication Phase ===
    comm_start = MPI_Wtime();

    TransferEntry *global_results = NULL;
    if (rank == 0) {
        global_results = malloc(size * TOP_N * sizeof(TransferEntry));
    }

    // Gather Top 10
    MPI_Gather(top_10_local, TOP_N * sizeof(TransferEntry), MPI_BYTE,
               global_results, TOP_N * sizeof(TransferEntry), MPI_BYTE,
               0, MPI_COMM_WORLD);

    // Reduce Total Views
    MPI_Reduce(&local_total_views, &global_total_views, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    comm_end = MPI_Wtime();

    // -------------------------------------------------------
    // 2. Proper Measurement: Barrier before stopping timer
    // -------------------------------------------------------
    MPI_Barrier(MPI_COMM_WORLD);
    total_end = MPI_Wtime();

    // Final Print
    if (rank == 0) {
        qsort(global_results, size * TOP_N, sizeof(TransferEntry), cmp_entries);

        printf("\n=== MPI Performance Analysis (Processes: %d) ===\n", size);
        printf("Total Execution Time: %.6f seconds\n", total_end - total_start);
        printf("Computation Time:     %.6f seconds\n", comp_end - comp_start);
        printf("Communication Time:   %.6f seconds\n", comm_end - comm_start);
        

        printf("\n--- Top %d Most Visited Pages ---\n", TOP_N);
        for (int i = 0; i < TOP_N; i++) {
            if (global_results[i].views != -1)
                printf("%d. %s : %lld views\n", i + 1, global_results[i].title, global_results[i].views);
        }
        free(global_results);
    }

    free_table();
    MPI_Finalize();
    return 0;
}