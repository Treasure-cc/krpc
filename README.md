# Krpc

基于用户提供的 Krpc 源码逐步重建的 C++20 RPC 框架。当前实现请求和响应的字节帧编解码，并提供 CTest。项目保留参考源码附带的 GPL-3.0 许可证。

## 构建和测试

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

当前阶段需要支持 C++20 的编译器和 CMake 3.16 或更新版本。

## 开发顺序

1. 请求与响应的长度帧、分段输入和长度校验（已完成）
2. Protobuf RPC 元数据和进程内服务注册、请求分发
3. Muduo TCP 服务端、客户端与本地 RPC 往返测试
4. 连接池与错误、超时处理
5. ZooKeeper 服务发现和负载均衡
6. 集成测试与可复现的性能基准

开发记录见 [中文开发日志](docs/development_log.md)。
