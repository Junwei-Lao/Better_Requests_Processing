#include <postgresql/libpq-fe.h>
#include <iostream>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    const char* conninfo =
        "host=127.0.0.1 port=5432 dbname=perf user=perf password=perf";

    if (argc > 1) {
        conninfo = argv[1];
    }

    PGconn* conn = PQconnectdb(conninfo);
    if (PQstatus(conn) != CONNECTION_OK) {
        std::cerr << PQerrorMessage(conn);
        return 1;
    }

    // Insert test row
    PGresult* res = PQexec(
        conn,
        "INSERT INTO items (sig, payload) "
        "VALUES (999999, E'\\\\xDEADBEEF')"
    );

    if (PQresultStatus(res) != PGRES_COMMAND_OK) {
        std::cerr << "[error] Insert failed:\n"
                  << PQerrorMessage(conn);
        PQclear(res);
        PQfinish(conn);
        return 1;
    }
    PQclear(res);

    // Read test row
    res = PQexec(
        conn,
        "SELECT payload FROM items WHERE sig = 999999"
    );

    if (PQresultStatus(res) != PGRES_TUPLES_OK) {
        std::cerr << "[error] Select failed:\n"
                  << PQerrorMessage(conn);
        PQclear(res);
        PQfinish(conn);
        return 1;
    }

    int rows = PQntuples(res);
    std::cout << "[ok] Rows fetched: " << rows << "\n";

    if (rows > 0) {
        std::cout << "[ok] Payload length: "
                  << PQgetlength(res, 0, 0) << " bytes\n";
    }

    PQclear(res);
    PQfinish(conn);

    std::cout << "[test] PostgreSQL read/write test PASSED\n";
    return 0;
}
