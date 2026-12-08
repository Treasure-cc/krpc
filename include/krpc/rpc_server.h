#ifndef KRPC_RPC_SERVER_H
#define KRPC_RPC_SERVER_H

#include "krpc/service_registry.h"

#include <muduo/net/TcpServer.h>

namespace krpc {

class RpcServer
{
public:
    RpcServer(muduo::net::EventLoop& loop, const muduo::net::InetAddress& address,
              ServiceRegistry services);

    // Start in the owning event loop thread.
    void start();

private:
    void on_message(const muduo::net::TcpConnectionPtr& connection,
                    muduo::net::Buffer& buffer) const;

    ServiceRegistry services_;
    muduo::net::TcpServer server_;
};

} // namespace krpc

#endif
