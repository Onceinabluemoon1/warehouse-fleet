#include "fleet/net.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <stdexcept>
#include <system_error>

namespace fleet {
namespace {

[[noreturn]] void fail(const char* what) { throw std::system_error(errno, std::generic_category(), what); }

sockaddr_in resolve(const Endpoint& ep, int socktype) {
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = socktype;
  addrinfo* res = nullptr;
  const int rc = ::getaddrinfo(ep.host.c_str(), nullptr, &hints, &res);
  if (rc != 0 || res == nullptr) throw std::runtime_error("cannot resolve " + ep.host + ": " + ::gai_strerror(rc));
  sockaddr_in addr = *reinterpret_cast<sockaddr_in*>(res->ai_addr);
  ::freeaddrinfo(res);
  addr.sin_port = htons(ep.port);
  return addr;
}

sockaddr_in local(std::uint16_t port, bool any_interface) {
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = htonl(any_interface ? INADDR_ANY : INADDR_LOOPBACK);
  return addr;
}

std::uint16_t bound_port(int fd) {
  sockaddr_in addr{};
  socklen_t len = sizeof addr;
  if (::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len) != 0) fail("getsockname");
  return ntohs(addr.sin_port);
}

//true when fd is ready for `events` before the timeout
bool wait(int fd, short events, int timeout_ms) {
  pollfd p{fd, events, 0};
  for (;;) {
    const int rc = ::poll(&p, 1, timeout_ms);
    if (rc > 0) return true;
    if (rc == 0) return false;
    if (errno != EINTR) fail("poll");
  }
}

void no_sigpipe(int fd) {
#ifdef SO_NOSIGPIPE
  int one = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#else
  (void)fd;
#endif
}

#ifdef MSG_NOSIGNAL
constexpr int kSendFlags = MSG_NOSIGNAL;
#else
constexpr int kSendFlags = 0;
#endif

}  //namespace

Fd::~Fd() {
  if (fd_ >= 0) ::close(fd_);
}

Fd& Fd::operator=(Fd&& o) noexcept {
  if (this != &o) {
    if (fd_ >= 0) ::close(fd_);
    fd_ = o.fd_;
    o.fd_ = -1;
  }
  return *this;
}

UdpSocket UdpSocket::bind(std::uint16_t port, bool any_interface) {
  Fd fd(::socket(AF_INET, SOCK_DGRAM, 0));
  if (!fd.valid()) fail("socket");
  const sockaddr_in addr = local(port, any_interface);
  if (::bind(fd.get(), reinterpret_cast<const sockaddr*>(&addr), sizeof addr) != 0) fail("bind");
  const std::uint16_t actual = bound_port(fd.get());
  return UdpSocket(std::move(fd), actual);
}

void UdpSocket::send_to(const Endpoint& to, const std::uint8_t* data, std::size_t len) {
  const sockaddr_in addr = resolve(to, SOCK_DGRAM);
  const ssize_t n = ::sendto(fd_.get(), data, len, 0, reinterpret_cast<const sockaddr*>(&addr), sizeof addr);
  if (n < 0 || static_cast<std::size_t>(n) != len) fail("sendto");
}

std::optional<std::vector<std::uint8_t>> UdpSocket::recv(int timeout_ms) {
  if (!wait(fd_.get(), POLLIN, timeout_ms)) return std::nullopt;
  std::vector<std::uint8_t> buf(2048);
  const ssize_t n = ::recvfrom(fd_.get(), buf.data(), buf.size(), 0, nullptr, nullptr);
  if (n < 0) fail("recvfrom");
  buf.resize(static_cast<std::size_t>(n));
  return buf;
}

TcpStream TcpStream::connect(const Endpoint& to, int timeout_ms) {
  const sockaddr_in addr = resolve(to, SOCK_STREAM);
  Fd fd(::socket(AF_INET, SOCK_STREAM, 0));
  if (!fd.valid()) fail("socket");
  const int flags = ::fcntl(fd.get(), F_GETFL, 0);
  ::fcntl(fd.get(), F_SETFL, flags | O_NONBLOCK);
  if (::connect(fd.get(), reinterpret_cast<const sockaddr*>(&addr), sizeof addr) != 0) {
    if (errno != EINPROGRESS) fail("connect");
    if (!wait(fd.get(), POLLOUT, timeout_ms)) {
      errno = ETIMEDOUT;
      fail("connect");
    }
    int err = 0;
    socklen_t len = sizeof err;
    ::getsockopt(fd.get(), SOL_SOCKET, SO_ERROR, &err, &len);
    if (err != 0) {
      errno = err;
      fail("connect");
    }
  }
  ::fcntl(fd.get(), F_SETFL, flags);
  int one = 1;
  ::setsockopt(fd.get(), IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  no_sigpipe(fd.get());
  return TcpStream(std::move(fd));
}

void TcpStream::send_all(const std::uint8_t* data, std::size_t len) {
  std::size_t sent = 0;
  while (sent < len) {
    const ssize_t n = ::send(fd_.get(), data + sent, len - sent, kSendFlags);
    if (n < 0) {
      if (errno == EINTR) continue;
      fail("send");
    }
    sent += static_cast<std::size_t>(n);
  }
}

std::optional<std::size_t> TcpStream::recv_some(std::uint8_t* buf, std::size_t cap, int timeout_ms) {
  if (!wait(fd_.get(), POLLIN, timeout_ms)) return 0;
  for (;;) {
    const ssize_t n = ::recv(fd_.get(), buf, cap, 0);
    if (n > 0) return static_cast<std::size_t>(n);
    if (n == 0) return std::nullopt;
    if (errno == ECONNRESET) return std::nullopt;
    if (errno != EINTR) fail("recv");
  }
}

TcpListener TcpListener::bind(std::uint16_t port, bool any_interface) {
  Fd fd(::socket(AF_INET, SOCK_STREAM, 0));
  if (!fd.valid()) fail("socket");
  int one = 1;
  ::setsockopt(fd.get(), SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  const sockaddr_in addr = local(port, any_interface);
  if (::bind(fd.get(), reinterpret_cast<const sockaddr*>(&addr), sizeof addr) != 0) fail("bind");
  if (::listen(fd.get(), 16) != 0) fail("listen");
  const std::uint16_t actual = bound_port(fd.get());
  return TcpListener(std::move(fd), actual);
}

std::optional<TcpStream> TcpListener::accept(int timeout_ms) {
  if (!wait(fd_.get(), POLLIN, timeout_ms)) return std::nullopt;
  Fd fd(::accept(fd_.get(), nullptr, nullptr));
  if (!fd.valid()) fail("accept");
  int one = 1;
  ::setsockopt(fd.get(), IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  no_sigpipe(fd.get());
  return TcpStream(std::move(fd));
}

}  //namespace fleet
