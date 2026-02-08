// worker.hpp
#pragma once
#include "fifo_queue.hpp"
#include "batch_queue.hpp"
#include "backend.hpp"
#include <thread>

void start_workers_fifo(int n, FIFOQueue<Request*>& q, Backend& b);
void start_workers_batch(int n, BatchQueue& q, Backend& b);
