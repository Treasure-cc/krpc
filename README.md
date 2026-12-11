# Krpc

基于用户提供的 Krpc 源码逐步重建的 C++20 RPC 框架。已实现帧编解码、Protobuf 请求元数据校验、服务注册与分发，以及基于 Muduo 服务端和同步 IPv4 客户端的本机 RPC。项目保留参考源码附带的 GPL-3.0 许可证。

## 构建和测试

需要 Linux、支持 C++20 的编译器、CMake 3.16 或更新版本、Muduo 的头文件和 `muduo_net`、`muduo_base` 库，以及同一安装版本的 Protobuf 3.12 或更新版开发库和 `protoc`。运行集成测试需要 Python 3。

从项目根目录分别构建 Debug 和 Release，并运行各自的测试。

```sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug --parallel
(cd build-debug && ctest --output-on-failure)

cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --parallel
(cd build-release && ctest --output-on-failure)
```

CMake 在构建目录中生成 Protobuf 代码。如果系统安装了多个版本，请在配置时通过 `Protobuf_PROTOC_EXECUTABLE`、`Protobuf_INCLUDE_DIR` 和 `Protobuf_LIBRARY` 选择同一套 Protobuf。如果 Muduo 安装在自定义路径，可通过 `CMAKE_PREFIX_PATH` 指定安装前缀。

## 本机 RPC 示例

在两个终端分别启动服务端和同步客户端。

```sh
./build-release/krpc_echo server 8000
./build-release/krpc_echo call 8000 "hello Krpc"
```

服务端监听 `127.0.0.1`，客户端应输出 `hello Krpc`。响应帧体的首字节表示调用状态，随后是序列化负载。同步客户端每次调用使用一条连接，连接、发送和接收共用 5 秒的默认超时。可在 `call` 命令的消息之后传入毫秒数，例如 `./build-release/krpc_echo call 8000 'hello Krpc' 1000`。

## 本机基础压测

使用 Release 构建。先在一个终端启动 `./build-release/krpc_echo server 8000`，再在另一个终端执行下面的命令。

```sh
./build-release/krpc_echo bench 8000 1000 "hello Krpc" 1000
```

这条命令顺序发出 1,000 次 Echo 调用，每次调用使用一条新连接，超时为 1,000 毫秒。输出包含尝试次数、成功和失败次数、成功率、每秒成功调用数，以及成功调用的平均延迟和 P50、P95、P99 延迟。吞吐量按整次运行的用时计算。任意调用失败时，命令输出汇总并以非零状态退出。

## 十天交付计划

首版原定 2026 年 12 月 14 日交付，已于 12 月 11 日通过验收。

| 日期 | 交付内容 |
| --- | --- |
| 12 月 5 日 | 定义 Protobuf 请求元数据，接入代码生成和帧编解码，覆盖往返与非法元数据（已完成） |
| 12 月 6 日 | 实现进程内服务注册、方法查找和请求分发，覆盖成功调用及未知方法（已完成） |
| 12 月 7 日 | 实现 Muduo TCP 服务端，将请求帧接入分发并回送响应（已完成） |
| 12 月 8 日 | 实现同步客户端，以同一个请求示例跑通本机 RPC（已完成） |
| 12 月 9 日 | 将回环调用加入 CTest，覆盖分段输入和连续帧（已完成） |
| 12 月 10 日 | 实现客户端调用超时，验证服务端未及时响应时能退出等待（已完成） |
| 12 月 11 日 | 补齐异常场景测试和基本错误返回，覆盖未知方法、非法请求和断连（已完成） |
| 12 月 12 日 | 加入基础压测命令，记录调用次数、成功率、吞吐量和延迟（已完成） |
| 12 月 13 日 | 完善运行文档，从干净目录构建并复现 RPC 演示和压测（已完成） |
| 12 月 14 日 | 修复剩余验收问题，运行 Debug 和 Release 的全量 CTest 并同步 GitHub（已验收） |

交付验收包括本机 RPC 往返、未知方法的错误返回、调用超时，以及 Debug 和 Release 的全部 CTest。基础压测记录调用次数、成功率、吞吐量和延迟。

后续迭代包含连接池、ZooKeeper 服务发现和动态负载均衡。

开发记录见 [中文开发日志](docs/development_log.md)。
