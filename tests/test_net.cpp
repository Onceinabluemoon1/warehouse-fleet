#include <gtest/gtest.h>

#include <numeric>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <vector>

#include "fleet/fault_injector.hpp"
#include "fleet/messages.hpp"
#include "fleet/net.hpp"

using namespace fleet;

TEST(Udp, DatagramRoundTripOnLoopback) {
  UdpSocket rx = UdpSocket::bind(0);
  UdpSocket tx = UdpSocket::bind(0);
  ASSERT_NE(rx.port(), 0);
  Telemetry t;
  t.robot_id = 7;
  t.seq = 42;
  const auto bytes = encode(t);
  tx.send_to({"127.0.0.1", rx.port()}, bytes.data(), bytes.size());
  const auto got = rx.recv(1000);
  ASSERT_TRUE(got.has_value());
  const auto back = decode_telemetry(got->data(), got->size());
  ASSERT_TRUE(back.has_value());
  EXPECT_EQ(*back, t);
}

TEST(Udp, RecvTimesOutWhenNothingArrives) {
  UdpSocket rx = UdpSocket::bind(0);
  EXPECT_FALSE(rx.recv(20).has_value());
}

TEST(Udp, DatagramBoundariesArePreserved) {
  UdpSocket rx = UdpSocket::bind(0);
  UdpSocket tx = UdpSocket::bind(0);
  const std::uint8_t a[] = {1, 2, 3};
  const std::uint8_t b[] = {4, 5};
  tx.send_to({"127.0.0.1", rx.port()}, a, sizeof a);
  tx.send_to({"127.0.0.1", rx.port()}, b, sizeof b);
  EXPECT_EQ(rx.recv(1000)->size(), 3U);
  EXPECT_EQ(rx.recv(1000)->size(), 2U);
}

TEST(Udp, PeerIsFoundByHostname) {
  UdpSocket rx = UdpSocket::bind(0);
  UdpSocket tx = UdpSocket::bind(0);
  const std::uint8_t byte = 9;
  tx.send_to({"localhost", rx.port()}, &byte, 1);
  const auto got = rx.recv(1000);
  ASSERT_TRUE(got.has_value());
  EXPECT_EQ((*got)[0], 9);
}

TEST(Udp, LossInjectedAtTheSenderMatchesWhatArrives) {
  UdpSocket rx = UdpSocket::bind(0);
  UdpSocket tx = UdpSocket::bind(0);
  FaultPlan plan;
  plan.loss = 0.3;
  FaultInjector faults(plan, 513);
  for (std::uint64_t seq = 1; seq <= 200; ++seq) {
    if (faults.schedule(0).empty()) continue;
    Telemetry t;
    t.seq = seq;
    const auto bytes = encode(t);
    tx.send_to({"127.0.0.1", rx.port()}, bytes.data(), bytes.size());
  }
  std::uint64_t received = 0;
  while (rx.recv(50).has_value()) ++received;
  EXPECT_EQ(received, faults.sent() - faults.dropped());
  EXPECT_GT(faults.dropped(), 30U);
  EXPECT_LT(faults.dropped(), 90U);
}

TEST(Tcp, BytesArriveInOrder) {
  TcpListener listener = TcpListener::bind(0);
  TcpStream client = TcpStream::connect({"127.0.0.1", listener.port()}, 1000);
  auto server = listener.accept(1000);
  ASSERT_TRUE(server.has_value());
  const std::uint8_t msg[] = {10, 20, 30, 40};
  client.send_all(msg, sizeof msg);
  std::uint8_t buf[16];
  std::size_t got = 0;
  while (got < sizeof msg) {
    const auto n = server->recv_some(buf + got, sizeof buf - got, 1000);
    ASSERT_TRUE(n.has_value());
    ASSERT_GT(*n, 0U);
    got += *n;
  }
  EXPECT_EQ(std::vector<std::uint8_t>(buf, buf + got), std::vector<std::uint8_t>(msg, msg + sizeof msg));
}

TEST(Tcp, ALargeSendArrivesCompleteAcrossSeveralReads) {
  TcpListener listener = TcpListener::bind(0);
  TcpStream client = TcpStream::connect({"127.0.0.1", listener.port()}, 1000);
  auto server = listener.accept(1000);
  ASSERT_TRUE(server.has_value());
  std::vector<std::uint8_t> out(1 << 20);
  std::iota(out.begin(), out.end(), std::uint8_t{0});
  std::thread writer([&] { client.send_all(out.data(), out.size()); });
  std::vector<std::uint8_t> in;
  std::vector<std::uint8_t> buf(4096);
  int reads = 0;
  while (in.size() < out.size()) {
    const auto n = server->recv_some(buf.data(), buf.size(), 2000);
    ASSERT_TRUE(n.has_value());
    ASSERT_GT(*n, 0U);
    in.insert(in.end(), buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(*n));
    ++reads;
  }
  writer.join();
  EXPECT_EQ(in, out);
  EXPECT_GT(reads, 1);
}

TEST(Tcp, RecvReportsTimeoutAndPeerCloseDifferently) {
  TcpListener listener = TcpListener::bind(0);
  TcpStream client = TcpStream::connect({"127.0.0.1", listener.port()}, 1000);
  auto server = listener.accept(1000);
  ASSERT_TRUE(server.has_value());
  std::uint8_t buf[8];
  const auto quiet = server->recv_some(buf, sizeof buf, 20);
  ASSERT_TRUE(quiet.has_value());
  EXPECT_EQ(*quiet, 0U);
  client.close();
  EXPECT_FALSE(server->recv_some(buf, sizeof buf, 1000).has_value());
}

TEST(Tcp, AcceptTimesOutWhenNobodyConnects) {
  TcpListener listener = TcpListener::bind(0);
  EXPECT_FALSE(listener.accept(20).has_value());
}

TEST(Tcp, ConnectToAClosedPortFails) {
  std::uint16_t port = 0;
  { port = TcpListener::bind(0).port(); }
  EXPECT_THROW(TcpStream::connect({"127.0.0.1", port}, 500), std::system_error);
}
