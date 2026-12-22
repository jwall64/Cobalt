#include <gtest/gtest.h>

#include <Cobalt/Platform/Socket.hpp>

#include <atomic>
#include <bit>
#include <cstring>
#include <string>
#include <thread>

namespace {

constexpr co::u32 loopbackIPv4() {
    if constexpr (std::endian::native == std::endian::little) {
        return 0x0100007Fu;
    } else {
        return 0x7F000001u;
    }
}

co::u16 pickFreeTcpPort() {
    static std::atomic<co::u16> nextPort{ 49152 };
    for (int i = 0; i < 1000; ++i) {
        co::u16 port = nextPort.fetch_add(1);
        if (port < 49152 || port >= 65500) {
            nextPort.store(49152);
            port = 49152;
        }
        co::ServerSocket probe;
        if (co::ServerSocket::listen(port, co::SocketType::TCP, &probe).success()) {
            probe.close();
            return port;
        }
    }
    return 0;
}

} // namespace

TEST(SocketTest, DefaultConstructedSocketsAreClosedAndSafe) {
    co::Socket client;
    EXPECT_TRUE(client.isClosed());
    client.close();

    co::ServerSocket server;
    EXPECT_TRUE(server.isClosed());
    server.close();

    co::Socket accepted;
    EXPECT_TRUE(server.accept(&accepted).error());
}

TEST(SocketTest, ValidatesSocketTypeAndNullOutputs) {
    const auto invalidType = static_cast<co::SocketType>(99);
    co::Socket client;
    co::ServerSocket server;

    EXPECT_EQ(co::Socket::connectIPv4(loopbackIPv4(), 12345, invalidType, &client), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::Socket::connectIPv4(loopbackIPv4(), 12345, co::SocketType::TCP, nullptr), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::ServerSocket::listen(12345, invalidType, &server), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::ServerSocket::listen(12345, co::SocketType::TCP, nullptr), co::Result::INVALID_ARGUMENT);
}

TEST(SocketTest, ConnectToUnboundPortFails) {
    const co::u16 port = pickFreeTcpPort();
    ASSERT_NE(port, 0u);

    co::Socket client;
    EXPECT_EQ(co::Socket::connectIPv4(loopbackIPv4(), port, co::SocketType::TCP, &client), co::Result::IO_ERROR);
    EXPECT_TRUE(client.isClosed());
}

TEST(SocketTest, TcpServerAndClientExchangeData) {
    const co::u16 port = pickFreeTcpPort();
    ASSERT_NE(port, 0u);

    co::ServerSocket server;
    ASSERT_EQ(co::ServerSocket::listen(port, co::SocketType::TCP, &server), co::Result::SUCCESS);
    EXPECT_FALSE(server.isClosed());

    std::atomic<bool> serverOk{ false };
    std::string serverReceived;

    std::thread serverThread([&]() {
        co::Socket accepted;
        if (server.accept(&accepted).error()) {
            return;
        }

        char buf[64]{};
        co::Reader reader = accepted;
        if (reader.readAll(buf, 5).error()) {
            return;
        }
        serverReceived.assign(buf, 5);

        co::Writer writer = accepted;
        if (writer.writeAll("world", 5).error()) {
            return;
        }

        accepted.close();
        serverOk.store(true);
    });

    co::Socket client;
    ASSERT_EQ(co::Socket::connectIPv4(loopbackIPv4(), port, co::SocketType::TCP, &client), co::Result::SUCCESS);
    EXPECT_FALSE(client.isClosed());

    ASSERT_EQ(client.writer().writeAll("hello", 5), co::Result::SUCCESS);

    char reply[5]{};
    ASSERT_EQ(client.reader().readAll(reply, 5), co::Result::SUCCESS);
    EXPECT_EQ(std::string(reply, 5), "world");

    client.close();
    EXPECT_TRUE(client.isClosed());

    serverThread.join();
    EXPECT_TRUE(serverOk.load());
    EXPECT_EQ(serverReceived, "hello");

    server.close();
    EXPECT_TRUE(server.isClosed());
}

TEST(SocketTest, UdpConnectSucceeds) {
    const co::u16 port = pickFreeTcpPort();
    ASSERT_NE(port, 0u);

    co::Socket udp;
    ASSERT_EQ(co::Socket::connectIPv4(loopbackIPv4(), port, co::SocketType::UDP, &udp), co::Result::SUCCESS);
    EXPECT_FALSE(udp.isClosed());
    udp.close();
    EXPECT_TRUE(udp.isClosed());
}
