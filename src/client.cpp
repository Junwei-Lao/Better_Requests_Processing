#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <random>
#include <chrono>

static std::string make_http_request(uint64_t sig) {
    return
        "GET /query?sig=" + std::to_string(sig) + " HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Connection: close\r\n"
        "\r\n";
}

static void send_one_request(const std::string& host, int port, uint64_t sig) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, host.c_str(), &addr.sin_addr);

    if (connect(fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        close(fd);
        return;
    }

    std::string req = make_http_request(sig);
    send(fd, req.data(), req.size(), 0);

    // Drain response (don’t care about contents)
    char buf[1024];
    while (recv(fd, buf, sizeof(buf), 0) > 0) {}

    close(fd);
}

int main(int argc, char** argv) {
    // ---- Config knobs ----
    std::string host = "127.0.0.1";
    int port = 9090;

    int total_requests = 10000;
    int concurrency = 32;

    bool ddos_mode = false;
    int burst_size = 1000;
    int burst_pause_ms = 50;

    uint64_t sig_space = 1024;   // number of similarity buckets

    // ---- Parse args (minimal) ----
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--requests")) total_requests = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--concurrency")) concurrency = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--ddos")) ddos_mode = true;
        else if (!strcmp(argv[i], "--burst-size")) burst_size = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--burst-pause-ms")) burst_pause_ms = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--sig-space")) sig_space = atoll(argv[++i]);
    }

    std::mt19937_64 rng(std::random_device{}());
    std::uniform_int_distribution<uint64_t> sig_dist(0, sig_space - 1);

    auto worker = [&](int id) {
        int sent = 0;
        while (sent < total_requests / concurrency) {
            int batch = ddos_mode ? burst_size : 1;

            for (int i = 0; i < batch; i++) {
                uint64_t sig = sig_dist(rng);
                send_one_request(host, port, sig);
                sent++;
            }

            if (ddos_mode) {
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(burst_pause_ms));
            }
        }
    };

    // ---- Launch threads ----
    std::vector<std::thread> threads;
    for (int i = 0; i < concurrency; i++) {
        threads.emplace_back(worker, i);
    }
    for (auto& t : threads) t.join();

    std::cout << "Client finished\n";
}
