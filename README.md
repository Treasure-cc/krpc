# Krpc

基于用户提供的 Krpc 源码逐步重建的 C++20 RPC 框架。当前实现请求和响应的字节帧编解码，并提供 CTest。项目保留参考源码附带的 GPL-3.0 许可证。

## 构建和测试

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

当前阶段需要支持 C++20 的编译器和 CMake 3.16 或更新版本。

## 两周交付计划

目标日期为 2026 年 12 月 18 日。请求和响应的帧编解码已完成。

| 时间 | 交付内容 |
| --- | --- |
| 第 1～4 天 | Protobuf RPC 元数据、进程内服务注册和请求分发，配套单元测试 |
| 第 5～9 天 | Muduo TCP 服务端、客户端和本地 RPC 示例，覆盖回环调用的集成测试 |
| 第 10～14 天 | 调用超时与基本错误返回、异常场景测试、基础压测命令和运行文档 |

交付验收包括本机 RPC 往返、未知方法的错误返回、调用超时，以及 Debug 和 Release 的全部 CTest。基础压测记录调用次数、成功率、吞吐量和延迟。

后续迭代包含连接池、ZooKeeper 服务发现和动态负载均衡。

开发记录见 [中文开发日志](docs/development_log.md)。
