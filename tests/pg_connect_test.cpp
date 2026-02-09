#include <postgresql/libpq-fe.h>
#include <iostream>
#include <cstdlib>

int main(int argc, char** argv) {
    const char* conninfo =
        "host=127.0.0.1 port=5432 dbname=perf user=perf password=perf";

    if (argc > 1) {
        conninfo = argv[1];  // allow override from CLI
    }

    std::cout << "[test] Connecting to PostgreSQL...\n";

    PGconn* conn = PQconnectdb(conninfo);

    if (!conn) {
        std::cerr << "[error] PQconnectdb returned nullptr\n";
        return 1;
    }

    if (PQstatus(conn) != CONNECTION_OK) {
        std::cerr << "[error] Connection failed:\n"
                  << PQerrorMessage(conn);
        PQfinish(conn);
        return 1;
    }

    std::cout << "[ok] Connected successfully\n";
    std::cout << "[info] Server version: "
              << PQserverVersion(conn) << "\n";

    // Simple sanity query
    PGresult* res = PQexec(conn, "SELECT 1");

    if (!res) {
        std::cerr << "[error] PQexec returned nullptr\n";
        PQfinish(conn);
        return 1;
    }

    if (PQresultStatus(res) != PGRES_TUPLES_OK) {
        std::cerr << "[error] Query failed:\n"
                  << PQerrorMessage(conn);
        PQclear(res);
        PQfinish(conn);
        return 1;
    }

    std::cout << "[ok] Query result: "
              << PQgetvalue(res, 0, 0) << "\n";

    PQclear(res);
    PQfinish(conn);

    std::cout << "[test] PostgreSQL connection test PASSED\n";
    return 0;
}
