// hal_server_main.cpp — standalone HAL gRPC server entry point.
//
// Usage:
//   hal_server [<address>]
//   hal_server 0.0.0.0:50051      # default
//   hal_server 127.0.0.1:9090
//
// TLS configuration (environment variables):
//   HAL_TLS_CERT   — path to PEM-encoded server certificate
//   HAL_TLS_KEY    — path to PEM-encoded server private key
//   HAL_TLS_CA     — path to PEM-encoded CA certificate (enables mutual TLS)
//
// When HAL_TLS_CERT and HAL_TLS_KEY are both set, the server uses TLS.
// When HAL_TLS_CA is also set, client certificates are required (mTLS).
// A partial TLS configuration (cert without key or key without cert) is a
// fatal error, never a silent fallback to insecure.
// Without TLS variables the server runs insecure on loopback only; listening
// on a non-loopback address insecurely requires HAL_ALLOW_INSECURE_NETWORK=1.

#include "server/hal_service_impl.h"
#include "server/module_registry_all.h"

#include <grpcpp/grpcpp.h>
#include <grpcpp/security/server_credentials.h>

#include <pthread.h>

#include <csignal>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

static std::unique_ptr<grpc::Server> g_server;

// Read a file into a string. Returns empty on error.
static std::string readFile(const char* path) {
    std::ifstream f(path);
    if (!f.is_open()) return {};
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static std::shared_ptr<grpc::ServerCredentials> buildCredentials() {
    const char* cert_path = std::getenv("HAL_TLS_CERT");
    const char* key_path  = std::getenv("HAL_TLS_KEY");
    const char* ca_path   = std::getenv("HAL_TLS_CA");

    if (cert_path || key_path) {
        if (!cert_path || !key_path) {
            std::cerr << "[hal_server] ERROR: HAL_TLS_CERT and HAL_TLS_KEY must be set together.\n";
            std::exit(1);
        }
        std::string cert = readFile(cert_path);
        std::string key  = readFile(key_path);
        if (cert.empty() || key.empty()) {
            std::cerr << "[hal_server] ERROR: TLS cert/key files not readable. Aborting.\n";
            std::exit(1);
        }
        grpc::SslServerCredentialsOptions ssl_opts(
            ca_path ? GRPC_SSL_REQUEST_AND_REQUIRE_CLIENT_CERTIFICATE_AND_VERIFY
                    : GRPC_SSL_DONT_REQUEST_CLIENT_CERTIFICATE);
        ssl_opts.pem_key_cert_pairs.push_back({key, cert});
        if (ca_path) {
            std::string ca = readFile(ca_path);
            if (ca.empty()) {
                std::cerr << "[hal_server] ERROR: TLS CA file not readable. Aborting.\n";
                std::exit(1);
            }
            ssl_opts.pem_root_certs = ca;
        }
        std::cout << "[hal_server] TLS enabled"
                  << (ca_path ? " (mTLS)" : "") << "\n";
        return grpc::SslServerCredentials(ssl_opts);
    }

    std::cerr << "[hal_server] WARNING: TLS not configured — running insecure mode "
                 "(loopback only unless HAL_ALLOW_INSECURE_NETWORK=1).\n";
    return grpc::InsecureServerCredentials();
}

// True when the listen address binds loopback only.
static bool isLoopbackAddress(const std::string& address) {
    auto colon = address.rfind(':');
    if (colon == std::string::npos) return false;
    std::string host = address.substr(0, colon);
    return host == "127.0.0.1" || host == "localhost" || host == "::1" || host == "[::1]";
}

int main(int argc, char* argv[]) {
    const std::string address = (argc > 1) ? argv[1] : "127.0.0.1:50051";

    // Insecure listening on a non-loopback address requires explicit opt-in —
    // anyone who can reach the port could run hardware tests.
    const bool tls_configured = std::getenv("HAL_TLS_CERT") && std::getenv("HAL_TLS_KEY");
    if (!tls_configured && !isLoopbackAddress(address) && !std::getenv("HAL_ALLOW_INSECURE_NETWORK")) {
        std::cerr << "[hal_server] ERROR: refusing insecure listen on non-loopback address "
                  << address << ". Configure TLS (HAL_TLS_CERT/HAL_TLS_KEY) or set "
                  << "HAL_ALLOW_INSECURE_NETWORK=1 to override.\n";
        return 1;
    }

    // Block SIGINT/SIGTERM in this thread before any others are created;
    // every thread created afterwards inherits the blocked mask, so signals
    // never interrupt arbitrary code (async-signal-safety). The main thread
    // consumes them via sigwait() below.
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    if (pthread_sigmask(SIG_BLOCK, &mask, nullptr) != 0) {
        std::cerr << "[hal_server] failed to block signals\n";
        return 1;
    }

    // Build the service with all 35 HAL modules registered.
    auto registry = hal::server::CreateDefaultRegistry();
    hal::server::HalServiceImpl service(std::move(registry));

    grpc::ServerBuilder builder;
    builder.AddListeningPort(address, buildCredentials());
    builder.RegisterService(&service);

    // Allow large messages — test data blobs can be sizable.
    builder.SetMaxReceiveMessageSize(64 * 1024 * 1024);  // 64 MB
    builder.SetMaxSendMessageSize(64 * 1024 * 1024);

    g_server = builder.BuildAndStart();
    if (!g_server) {
        std::cerr << "[hal_server] failed to start on " << address << "\n";
        return 1;
    }

    std::cout << "[hal_server] listening on " << address << "\n";

    int sig = 0;
    sigwait(&mask, &sig);
    std::cout << "\n[hal_server] signal " << sig << ", shutting down...\n";
    // Deadline-bounded shutdown so open streams are cancelled, not aborted.
    g_server->Shutdown(std::chrono::system_clock::now() + std::chrono::seconds(5));
    g_server->Wait();
    return 0;
}
