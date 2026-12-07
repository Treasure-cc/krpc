# Krpc

基于用户提供的 Krpc 源码逐步重建的 C++20 RPC 框架。当前实现帧编解码、Protobuf 请求元数据校验、进程内服务注册和请求分发，并提供 CTest。项目保留参考源码附带的 GPL-3.0 许可证。

## 构建和测试

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

需要支持 C++20 的编译器、CMake 3.16 或更新版本，以及同一安装版本的 Protobuf 3.12 或更新版开发库和 `protoc`。CMake 在构建目录中生成 Protobuf 代码。若本机有多个 Protobuf 版本，可配置 `Protobuf_PROTOC_EXECUTABLE`、`Protobuf_INCLUDE_DIR` 和 `Protobuf_LIBRARY` 来选择同一套安装。

## 十天交付计划

首版目标为 2026 年 12 月 14 日。请求和响应的帧编解码已完成。

| 日期 | 交付内容 |
| --- | --- |
| 12 月 5 日 | 定义 Protobuf 请求元数据，接入代码生成和帧编解码，覆盖往返与非法元数据（已完成） |
| 12 月 6 日 | 实现进程内服务注册、方法查找和请求分发，覆盖成功调用及未知方法（已完成） |
| 12 月 7 日 | 实现 Muduo TCP 服务端，将请求帧接入分发并回送响应 |
| 12 月 8 日 | 实现同步客户端，以同一个请求示例跑通本机 RPC |
| 12 月 9 日 | 将回环调用加入 CTest，覆盖分段输入和连续帧 |
| 12 月 10 日 | 实现客户端调用超时，验证服务端未及时响应时能退出等待 |
| 12 月 11 日 | 补齐异常场景测试和基本错误返回，覆盖未知方法、非法请求和断连 |
| 12 月 12 日 | 加入基础压测命令，记录调用次数、成功率、吞吐量和延迟 |
| 12 月 13 日 | 完善运行文档，从干净目录构建并复现 RPC 演示和压测 |
| 12 月 14 日 | 修复剩余验收问题，运行 Debug 和 Release 的全量 CTest 并同步 GitHub |

交付验收包括本机 RPC 往返、未知方法的错误返回、调用超时，以及 Debug 和 Release 的全部 CTest。基础压测记录调用次数、成功率、吞吐量和延迟。

后续迭代包含连接池、ZooKeeper 服务发现和动态负载均衡。

开发记录见 [中文开发日志](docs/development_log.md)。
