#include "rpcClient.h"
#include <memory>
#include <string>

#include <grpcpp/grpcpp.h>
#include "accumulator.grpc.pb.h"
#include "accumulator.pb.h"

int
RpcClient::AddWordCount(std::string text, int* cumulative_out) {
  AddWordCountRequest request;
  request.set_text(text);
  // Milestone1
  grpc::ClientContext context;
  AddWordCountReply reply;
  Status status = stub_->AddWordCount(&context, request, &reply);

  if (status.ok()) {
    if (cumulative_out != nullptr) {
      *cumulative_out = reply.cummulative_count();
    }
    return reply.word_count();
  } else {
    std::cerr << "Error adding word count. Code: " << status.error_code() << "Message: " << status.error_message() << std::endl;
    return -1;
  }
}

int
RpcClient::GetAllWordCount() {
  // Milestone1
  Empty request;
  grpc::ClientContext context;
  GetAllWordCountReply reply;

  Status status = stub_->GetAllWordCount(&context, request, &reply);

  if (status.ok()) {
    return reply.cummulative_count();
  } else {
    std::cerr << "Error getting total word count. Code: " << status.error_code() << "Message: " << status.error_message() << std::endl;
    return -1;
  }

}

std::string
RpcClient::ResetCounter() {
  // Milestone 2
  Empty request;
  grpc::ClientContext context;
  StandardReply reply;

  Status status = stub_->ResetCounter(&context, request, &reply);

  if (status.ok()) {
    return reply.message();
  } else {
    std::cerr << "Error reseting word counter. Code: " << status.error_code() << "Message: " << status.error_message() << std::endl;
    return "Failed to reset counter.";
  }

}

std::string
RpcClient::Shutdown() {
  Empty request;
  grpc::ClientContext context;
  StandardReply reply;
  Status status = stub_->Shutdown(&context, request, &reply);
  if (status.ok()) {
    return reply.message();
  } else {
    std::cerr << "Failed to request shutdown. code: "<< status.error_code()
              <<  " msg: %s." << status.error_message().c_str();
    return "Failed to request shutdown.";
  }
}
