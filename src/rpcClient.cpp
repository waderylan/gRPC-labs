#include "rpcClient.h"
#include <grpcpp/client_context.h>
#include <grpcpp/support/status.h>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <chrono>
#include <spdlog/spdlog.h>
#include <opentelemetry/trace/provider.h>
#include <opentelemetry/trace/scope.h>

#include <grpcpp/grpcpp.h>
#include "accumulator.grpc.pb.h"
#include "accumulator.pb.h"

RpcClient::RpcClient(std::shared_ptr<grpc::ChannelInterface> channel)
    : stub_(Accumulator::NewStub(channel)), rpcTracker(), clientId(0) {

  // TODO: Milestone 2
  // Generates a random clientId.
  // You may change the following code to get more creative.
  std::random_device rd;
  std::mt19937_64 gen(rd());
  std::uniform_int_distribution<uint64_t> dis;
  clientId = dis(gen);
}

std::pair<int, int> RpcClient::AddWordCount(std::string text) {
  AddWordCountRequest request;
  request.set_text(text);
  request.set_clientid(clientId);
  request.set_rpcid(rpcTracker.newRpcId());
  request.set_ackid(rpcTracker.ackId());

  AddWordCountReply reply;
  Status status;

  auto timeout = std::chrono::milliseconds(500);
  int maxRetryAttempts = 10;
  int baseBackoffMs = 200;

#ifdef TRACING
  auto tracer = opentelemetry::trace::Provider::GetTracerProvider()->GetTracer("wc_client");
  auto retrySpan = tracer->StartSpan("AddWordCountWithRetries");
  opentelemetry::trace::Scope retryScope(retrySpan);
#endif

  for (int attempt = 0; attempt < maxRetryAttempts; attempt++) {

    auto attemptTimeout = timeout * (1 << attempt);

    grpc::ClientContext context;
    context.set_deadline(std::chrono::system_clock::now() + attemptTimeout);

    status = stub_->AddWordCount(&context, request, &reply);

    if (status.ok()) {
#ifdef TRACING
      retrySpan->SetAttribute("final_status", "OK");
      retrySpan->SetAttribute("attempts_used", attempt + 1);
      retrySpan->End();
#endif
      rpcTracker.rpcFinished(request.rpcid());
      return {reply.word_count(), reply.cummulative_count()};
    } else {
      const auto code = status.error_code();
      int backoffMs = baseBackoffMs * (1 << attempt);

      std::cerr << "Attempt " << attempt + 1 << " to add to word count failed. code: " << code
                << " msg: " << status.error_message().c_str()
                << " timeout: " << attemptTimeout.count() << "ms" << " Backoff: " << backoffMs
                << std::endl;
      spdlog::warn("AddWordCount attempt {} failed: code={} msg='{}' timeout={}ms", attempt + 1,
                   static_cast<int>(code), status.error_message(), attemptTimeout.count());

      if (code == grpc::StatusCode::DEADLINE_EXCEEDED || code == grpc::StatusCode::UNAVAILABLE) {
        std::this_thread::sleep_for(std::chrono::milliseconds(backoffMs));
      } else {

        break;
      }
    }
  }

#ifdef TRACING
  retrySpan->SetAttribute("final_status", static_cast<int>(status.error_code()));
  retrySpan->End();
#endif

  std::cerr << "Failed to add word count after multiple retries."
            << "\ncode: " << status.error_code() << "\nmsg: " << status.error_message().c_str();
  return {-1, -1};
}

int RpcClient::GetAllWordCount() {
  Empty request;
  GetAllWordCountReply reply;
  grpc::ClientContext context;
  Status status = stub_->GetAllWordCount(&context, request, &reply);
  if (status.ok()) {
    return reply.cummulative_count();
  } else {
    std::cerr << "Failed to get all word count. code: " << status.error_code()
              << " msg: " << status.error_message().c_str();
    return -1;
  }
}

std::string RpcClient::ResetCounter() {
  Empty request;
  request.set_clientid(clientId);
  request.set_rpcid(rpcTracker.newRpcId());
  request.set_ackid(rpcTracker.ackId());

  StandardReply reply;
  Status status;

  auto timeout = std::chrono::milliseconds(500);
  int baseBackoffMs = 200;

#ifdef TRACING
  auto tracer = opentelemetry::trace::Provider::GetTracerProvider()->GetTracer("wc_client");
  auto retrySpan = tracer->StartSpan("ResetWordCountWithRetries");
  opentelemetry::trace::Scope retryScope(retrySpan);
#endif

  for (int attempt = 0; attempt < 4; ++attempt) {

    auto attemptTimeout = timeout * (1 << attempt);

    grpc::ClientContext context;
    context.set_deadline(std::chrono::system_clock::now() + attemptTimeout);

    status = stub_->ResetCounter(&context, request, &reply);

    if (status.ok()) {
    // TODO (Milestone 3): record rpcFinished to rpcTracker.
    rpcTracker.rpcFinished(request.rpcid());
#ifdef TRACING
      retrySpan->SetAttribute("final_status", "OK");
      retrySpan->SetAttribute("attempts_used", attempt + 1);
      retrySpan->End();
#endif
      return reply.message();
    } else {
      const auto code = status.error_code();

      std::cerr << "Attempt " << attempt + 1 << " to reset counter failed. code: " << code
                << " msg: " << status.error_message().c_str()
                << " timeout: " << attemptTimeout.count() << "ms" << std::endl;
      spdlog::warn("ResetCounter attempt {} failed: code={} msg='{}' timeout={}ms", attempt + 1,
                   static_cast<int>(code), status.error_message(), attemptTimeout.count());
      // Milestone 2: implement retry with exponential backoff.
      if (code == grpc::StatusCode::DEADLINE_EXCEEDED || code == grpc::StatusCode::UNAVAILABLE) {
        int backoffMs = baseBackoffMs * (1 << attempt);
        std::this_thread::sleep_for(std::chrono::milliseconds(backoffMs));
      } else {
        break;
      }
    }
  }

#ifdef TRACING
  retrySpan->SetAttribute("final_status", static_cast<int>(status.error_code()));
  retrySpan->End();
#endif

  std::cerr << "Failed to reset counter. code: " << status.error_code()
            << " msg: " << status.error_message().c_str();
  return "Failed to reset counter.";
}

std::string RpcClient::Shutdown() {
  Empty request;
  grpc::ClientContext context;
  StandardReply reply;
  Status status = stub_->Shutdown(&context, request, &reply);
  if (status.ok()) {
    return reply.message();
  } else {
    std::cerr << "Failed to request shutdown. code: " << status.error_code() << " msg: %s."
              << status.error_message().c_str();
    return "Failed to request shutdown.";
  }
}
