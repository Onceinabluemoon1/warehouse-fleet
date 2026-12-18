#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fleet {

//Owns a file descriptor and closes it once.
class Fd {
 public:
  Fd() = default;
  explicit Fd(int fd) : fd_(fd) {}
  ~Fd();
  Fd(Fd&& o) noexcept : fd_(o.fd_) { o.fd_ = -1; }
  Fd& operator=(Fd&& o) noexcept;
  Fd(const Fd&) = delete;
  Fd& operator=(const Fd&) = delete;
  int get() const { return fd_; }
  bool valid() const { return fd_ >= 0; }

 private:
  int fd_ = -1;
};

struct Endpoint {
  std::string host;  //name or address; resolved with getaddrinfo on every call
  std::uint16_t port = 0;
};

//IPv4 datagram socket. Errors other than a timeout throw std::system_error.
class UdpSocket {
 public:
  static UdpSocket bind(std::uint16_t port, bool any_interface = false);  //port 0 picks a free one
  std::uint16_t port() const { return port_; }
  void send_to(const Endpoint& to, const std::uint8_t* data, std::size_t len);
  std::optional<std::vector<std::uint8_t>> recv(int timeout_ms);  //nullopt on timeout

 private:
  UdpSocket(Fd fd, std::uint16_t port) : fd_(std::move(fd)), port_(port) {}
  Fd fd_;
  std::uint16_t port_;
};

//Connected IPv4 byte stream. A stream has no message boundaries: one send may arrive as several reads.
class TcpStream {
 public:
  static TcpStream connect(const Endpoint& to, int timeout_ms);
  explicit TcpStream(Fd fd) : fd_(std::move(fd)) {}
  void send_all(const std::uint8_t* data, std::size_t len);
  std::optional<std::size_t> recv_some(std::uint8_t* buf, std::size_t cap, int timeout_ms);  //0 on timeout, nullopt when the peer closed
  void close() { fd_ = Fd(); }

 private:
  Fd fd_;
};

class TcpListener {
 public:
  static TcpListener bind(std::uint16_t port, bool any_interface = false);
  std::uint16_t port() const { return port_; }
  std::optional<TcpStream> accept(int timeout_ms);  //nullopt on timeout

 private:
  TcpListener(Fd fd, std::uint16_t port) : fd_(std::move(fd)), port_(port) {}
  Fd fd_;
  std::uint16_t port_;
};

}  //namespace fleet
