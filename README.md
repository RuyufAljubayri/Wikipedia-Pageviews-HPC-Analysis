# Analysis of Wikipedia Pageviews: Parallel & Distributed Optimization

## Project Overview
This project focuses on processing massive real-world datasets from **Wikimedia Dumps**. The goal is to aggregate millions of records to identify the "Top 10 Most Visited Pages". We implemented and compared multiple high-performance computing strategies (Serial, OpenMP, MPI, and GPU) to evaluate speedup and efficiency.

## Repository Content
* **`baseline_serial.c`**: The original sequential implementation used to establish a performance baseline.
* **`Parallel-Loop-OpenMP.c`**: Multi-threaded implementation using **OpenMP**, exploring Static, Dynamic, and Guided scheduling strategies.
* **`Distributed-Computing-MPI.c`**: A distributed memory approach using **MPI** to partition the dataset across multiple processing nodes.
* **`GPU-Acceleration-Benchmarks.ipynb`**: GPU-accelerated implementation (CUDA) achieving massive parallelism for data sorting and aggregation.
* **`HPC-Performance-Dataset.csv`**: Sample of the Wikipedia Pageviews dataset used for benchmarking.

## Performance Insights & Reflections
> **"While we were absolutely amazed by the sheer speed and massive parallel power of the GPU in handling large-scale data, we concluded that the CPU remains indispensable; it is the essential foundation for managing system operations and sequential tasks."**

## Comparative Performance Analysis
Based on our benchmarking results for processing millions of Wikipedia records, here is the execution time breakdown:

| Version | Technology | Average Runtime (Seconds) | Performance Note |
| :--- | :--- | :--- | :--- |
| **Serial** | Single-core CPU | **~19.85s** | The baseline for sequential processing. |
| **OpenMP** | Multi-threaded CPU | **~4.92s** (8 Threads) | Significant speedup through parallel loops. |
| **MPI** | Distributed Nodes | **~2.14s** | High efficiency through workload distribution. |
| **GPU** | NVIDIA CUDA | **0.167s** | **The Absolute Winner:** Near-instantaneous aggregation. |

### Technical Metrics:
* **Speedup Factor:** The GPU implementation achieved approximately **118x speedup** compared to the Serial baseline.
* **Scheduling Tuning:** Evaluated Static, Dynamic, and Guided strategies to find the optimal load balance for Wikipedia pageview data.
* **Scaling:** Analyzed both Strong and Weak scaling to measure system performance and stability.

## Technologies Used
* **Languages:** C, Python (for GPU Notebook).
* **APIs & Frameworks:** OpenMP, MPI, NVIDIA CUDA.
* **Dataset:** Wikipedia Pageviews (Wikimedia Dumps).