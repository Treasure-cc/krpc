#include "krpc/rpc_server.h"

#include "rpc_reply.h"

#include <muduo/net/Buffer.h>
#include <muduo/net/TcpConnection.h>

#include <utility>

namespace krpc {

RpcServer::RpcServer(muduo::net::EventLoop& loop, const muduo::net::InetAddress& address,
                     ServiceRegistry services)
    : services_(std::move(services)), server_(&loop, address, "Krpc")
{
    server_.setMessageCallback(
        [this](const muduo::net::TcpConnectionPtr& connection,
               muduo::net::Buffer* buffer, muduo::Timestamp) {
            on_message(connection, *buffer);
        });
}

void RpcServer::start()
{
    server_.start();
}

void RpcServer::on_message(const muduo::net::TcpConnectionPtr& connection,
                           muduo::net::Buffer& buffer) const
{
    while (buffer.readableBytes() != 0) {
        const auto request = decode_rpc_request({buffer.peek(), buffer.readableBytes()});
        if (request.status == FrameStatus::need_more) {
            return;
        }
        if (request.consumed == 0) {
            connection->forceClose();
            return;
        }

        const auto result = request.status == FrameStatus::complete
            ? services_.dispatch(request.frame)
            : DispatchResult{DispatchStatus::invalid_request};
        buffer.retrieve(request.consumed);

        const auto wire = encode_rpc_reply(result);
        connection->send(wire.data(), static_cast<int>(wire.size()));
    }
}

} // namespace krpc
