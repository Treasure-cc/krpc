#include "krpc/rpc_client.h"
#include "krpc/rpc_server.h"

#include <google/protobuf/wrappers.pb.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>

#include <charconv>
#include <chrono>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <utility>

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

void run_client(std::uint16_t port, const char* text, std::chrono::milliseconds timeout)
{
    google::protobuf::StringValue message;
    message.set_value(text);
    const krpc::RpcClient client("127.0.0.1", port, timeout);
    const auto reply = client.call("Echo", "Say", message.SerializeAsString());
    if (reply.status != krpc::DispatchStatus::ok || !message.ParseFromString(reply.payload)) {
        throw std::runtime_error("Echo RPC returned an error");
    }
    std::cout << message.value() << '\n';
}

} // namespace

int main(int argc, char* argv[])
{
    const std::string_view mode = argc >= 2 ? argv[1] : "";
    if ((mode != "server" || argc != 3) && (mode != "call" || (argc != 4 && argc != 5))) {
        std::cerr << "Usage: krpc_echo server PORT | krpc_echo call PORT MESSAGE [TIMEOUT_MS]\n";
        return 1;
    }

    const std::string_view port_text(argv[2]);
    std::uint16_t port = 0;
    const auto* end = port_text.data() + port_text.size();
    const auto parsed = std::from_chars(port_text.data(), end, port);
    if (parsed.ptr != end || parsed.ec != std::errc{} || port == 0) {
        std::cerr << "Expected a port between 1 and 65535\n";
        return 1;
    }

    try {
        if (mode == "server") {
            run_server(port);
        } else {
            int timeout_ms = 5000;
            if (argc == 5) {
                const std::string_view input(argv[4]);
                const auto* timeout_end = input.data() + input.size();
                const auto value = std::from_chars(input.data(), timeout_end, timeout_ms);
                if (value.ptr != timeout_end || value.ec != std::errc{} || timeout_ms <= 0) {
                    throw std::invalid_argument("Expected a positive timeout in milliseconds");
                }
            }
            run_client(port, argv[3], std::chrono::milliseconds(timeout_ms));
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
