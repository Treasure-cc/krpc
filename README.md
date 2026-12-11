# Krpc

基于用户提供的 Krpc 源码逐步重建的 C++20 RPC 框架。已实现帧编解码、Protobuf 请求元数据校验、服务注册与分发，以及基于 Muduo 服务端和同步 IPv4 客户端的本机 RPC。项目保留参考源码附带的 GPL-3.0 许可证。

## 构建和测试

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

需要 Linux、支持 C++20 的编译器、CMake 3.16 或更新版本、Muduo 的头文件和 `muduo_net`、`muduo_base` 库，以及同一安装版本的 Protobuf 3.12 或更新版开发库和 `protoc`。运行集成测试需要 Python 3。CMake 在构建目录中生成 Protobuf 代码。若本机有多个 Protobuf 版本，可配置 `Protobuf_PROTOC_EXECUTABLE`、`Protobuf_INCLUDE_DIR` 和 `Protobuf_LIBRARY` 来选择同一套安装。

## 本机 RPC 示例

在两个终端分别启动服务端和同步客户端。

```sh
./build/krpc_echo server 8000
./build/krpc_echo call 8000 "hello Krpc"
```

服务端监听 `127.0.0.1`，客户端应输出 `hello Krpc`。响应帧体的首字节表示调用状态，随后是序列化负载。同步客户端每次调用使用一条连接，连接、发送和接收共用 5 秒的默认超时。可在 `call` 命令的消息之后传入毫秒数，例如 `./build/krpc_echo call 8000 'hello Krpc' 1000`。

## 本机基础压测

使用 Release 构建。在一个终端启动 `./build/krpc_echo server 8000`，在另一个终端运行：

```sh
./build/krpc_echo bench 8000 1000 "hello Krpc" 1000
```

这条命令顺序发出 1,000 次 Echo 调用，每次调用使用一条新连接，超时为 1,000 毫秒。输出包含尝试次数、成功和失败次数、成功率、每秒成功调用数，以及成功调用的平均延迟和 P50、P95、P99 延迟。吞吐量按整次运行的用时计算。任意调用失败时，命令输出汇总并以非零状态退出。

## 十天交付计划

首版目标为 2026 年 12 月 14 日。请求和响应的帧编解码已完成。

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
| 12 月 13 日 | 完善运行文档，从干净目录构建并复现 RPC 演示和压测 |
| 12 月 14 日 | 修复剩余验收问题，运行 Debug 和 Release 的全量 CTest 并同步 GitHub |

交付验收包括本机 RPC 往返、未知方法的错误返回、调用超时，以及 Debug 和 Release 的全部 CTest。基础压测记录调用次数、成功率、吞吐量和延迟。

后续迭代包含连接池、ZooKeeper 服务发现和动态负载均衡。

开发记录见 [中文开发日志](docs/development_log.md)。
