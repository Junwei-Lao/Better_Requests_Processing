# High-Performance Request Processing Server

## Overview

This project compares two approaches for handling many similar TCP requests:

- FIFO processing: handle requests in arrival order, one-by-one.
- Batch processing: group "similar" requests together and satisfy them with a single database fetch.

The batch processing mode is implemented to accelerate many concurrent GET requests that ask for the same data signature. When the server receives multiple GETs whose request body contains an identical signature, it collects them into a batch and issues a single PostgreSQL fetch that returns up to 50 matching contents. Responses are then distributed to the grouped clients.

## Key components

- `server.cpp`, `server.hpp` — main server implementation.
- `client.cpp` — test client used to generate requests.
- `fifo_queue.hpp` — FIFO request queue implementation.
- `batch_queue.hpp` — batching queue that groups similar requests by signature.
- `pg_backend.*` — PostgreSQL backend used by the batch mode to fetch matching rows.
- `mem_backend.*` — in-memory backend used for local testing.
- `worker.cpp`, `worker.hpp` — worker threads that handle requests from queues.

## Build

The repository includes a `Makefile` with targets to build the client and server. From the project root run:

```sh
make batch
```

Binaries are placed in `bin/` as `server` and `client`.

## Configuration and tuning

- `Makefile` exposes a `batch_time` parameter used to control how long the batcher waits to collect similar requests before issuing a DB fetch. Adjusting `batch_time` affects throughput and latency trade-offs; larger values increase batching (better throughput) but add latency for individual requests.
- The exact DB fetch size and batching behavior is implemented in the `batch_queue.hpp`/`worker.cpp` code and currently fetches up to 50 items per signature per batch.

## Running

Start a PostgreSQL server (if using the `pg_backend`) and ensure the schema under `sql/schema.sql` is applied. Then start the server and run clients to generate load:

```sh
# start server (background)
bin/server &

# run a client workload
bin/client --mode fifo   # FIFO workload
bin/client --mode batch  # Batch workload
```

Replace flags as needed — see `client.cpp` and `util_args.*` for available options used by the test client.


## Design notes

- Batching is signature-driven. The signature is carried in the GET request body; identical signatures are batched together.
- The current batch backend supports only PostgreSQL queries for fetching similar items; the design separates queueing from backend so additional backends can be added.
- Batch size is limited (50 results per fetch) to avoid overly large DB responses and to keep response distribution manageable.

## Extending or testing

- To test behavior without PostgreSQL, use the in-memory backend (`mem_backend.*`).
- To vary batching behavior, modify `batch_time` in the `Makefile` and re-run the experiments.
- There are small tests in `tests/` that exercise PG connectivity and basic read/write — useful when validating the DB backend.

