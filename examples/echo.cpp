#include "krpc/rpc_client.h"
#include "krpc/rpc_server.h"

#include <google/protobuf/wrappers.pb.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <exception>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

krpc::DispatchResult echo(std::string_view payload)
{
    google::protobuf::StringValue message;
    if (!message.ParseFromArray(payload.data(), static_cast<int>(payload.size()))) {
        return {krpc::DispatchStatus::invalid_request};
    }
    return {krpc::DispatchStatus::ok, message.SerializeAsString()};
}

void run_server(std::uint16_t port)
{
    muduo::net::EventLoop loop;
    krpc::ServiceRegistry services;
    services.register_method("Echo", "Say", echo);
    krpc::RpcServer server(loop, muduo::net::InetAddress(port, true), std::move(services));
    server.start();
    std::cout << "Krpc listening on 127.0.0.1:" << port << std::endl;
    loop.loop();
}

std::string encode_echo(const char* text)
{
    google::protobuf::StringValue message;
    message.set_value(text);
    return message.SerializeAsString();
}

std::string call_echo(const krpc::RpcClient& client, std::string_view payload)
{
    const auto reply = client.call("Echo", "Say", payload);
    google::protobuf::StringValue message;
    if (reply.status != krpc::DispatchStatus::ok || !message.ParseFromString(reply.payload)) {
        throw std::runtime_error("Echo RPC returned an error");
    }
    return std::move(*message.mutable_value());
}

int run_benchmark(const krpc::RpcClient& client, int calls, const char* text)
{
    using Clock = std::chrono::steady_clock;
    const auto payload = encode_echo(text);
    std::vector<double> latency_ms;
    int failures = 0;
    const auto started = Clock::now();
    for (int attempt = 0; attempt < calls; ++attempt) {
        const auto call_started = Clock::now();
        try {
            if (call_echo(client, payload) != text) {
                throw std::runtime_error("Echo RPC returned an unexpected message");
            }
        } catch (const std::runtime_error& error) {
            if (++failures == 1) {
                std::cerr << "First benchmark failure: " << error.what() << '\n';
            }
            continue;
        }
        latency_ms.push_back(
            std::chrono::duration<double, std::milli>(Clock::now() - call_started).count());
    }

    const double seconds = std::chrono::duration<double>(Clock::now() - started).count();
    const auto successes = latency_ms.size();
    std::cout << std::fixed << std::setprecision(3)
              << "calls=" << calls << " succeeded=" << successes << " failed=" << failures << '\n'
              << "success_rate_percent=" << (100.0 * successes / calls) << '\n'
              << "throughput_rps=" << (seconds > 0.0 ? successes / seconds : 0.0) << '\n';

    if (latency_ms.empty()) {
        std::cout << "latency_ms=n/a\n";
    } else {
        std::sort(latency_ms.begin(), latency_ms.end());
        const auto percentile = [&latency_ms](double fraction) {
            const auto rank = static_cast<std::size_t>(std::ceil(fraction * latency_ms.size()));
            return latency_ms[rank - 1];
        };
        const double mean = std::accumulate(latency_ms.begin(), latency_ms.end(), 0.0) / successes;
        std::cout << "latency_ms_mean=" << mean << " p50=" << percentile(0.50)
                  << " p95=" << percentile(0.95) << " p99=" << percentile(0.99) << '\n';
    }
    return failures == 0 ? 0 : 1;
}

template <typename Number>
Number positive_number(std::string_view input, const char* error)
{
    Number number{};
    const auto* end = input.data() + input.size();
    const auto parsed = std::from_chars(input.data(), end, number);
    if (parsed.ptr != end || parsed.ec != std::errc{} || number <= 0) {
        throw std::invalid_argument(error);
    }
    return number;
}

} // namespace

int main(int argc, char* argv[])
{
    const std::string_view mode = argc >= 2 ? argv[1] : "";
    const bool valid_arguments = (mode == "server" && argc == 3)
        || (mode == "call" && (argc == 4 || argc == 5))
        || (mode == "bench" && (argc == 5 || argc == 6));
    if (!valid_arguments) {
        std::cerr << "Usage:\n"
                  << "  krpc_echo server PORT\n"
                  << "  krpc_echo call PORT MESSAGE [TIMEOUT_MS]\n"
                  << "  krpc_echo bench PORT CALLS MESSAGE [TIMEOUT_MS]\n";
        return 1;
    }

    try {
        const auto port = positive_number<std::uint16_t>(argv[2], "Expected a port between 1 and 65535");
        if (mode == "server") {
            run_server(port);
            return 0;
        }

        const int timeout_index = mode == "call" ? 4 : 5;
        const int timeout_ms = argc > timeout_index
            ? positive_number<int>(argv[timeout_index], "Expected a positive timeout in milliseconds")
            : 5000;
        const krpc::RpcClient client("127.0.0.1", port, std::chrono::milliseconds(timeout_ms));
        if (mode == "call") {
            std::cout << call_echo(client, encode_echo(argv[3])) << '\n';
            return 0;
        }
        const int calls = positive_number<int>(argv[3], "Expected a positive call count");
        return run_benchmark(client, calls, argv[4]);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
