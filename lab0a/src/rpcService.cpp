#include "rpcService.h"
#include <grpcpp/support/status.h>
#include <memory>
#include <string>
#include <thread>
#include <chrono>

#include <grpcpp/grpcpp.h>
#include "accumulator.grpc.pb.h"
#include "accumulator.pb.h"

#define UNUSED(expr) (void)(expr)

using grpc::Server;
using grpc::ServerContext;
using grpc::Status;

std::unique_ptr<std::thread> shutdown_thread;

void
AccumulatorServiceImpl::setGrpcServer(grpc::Server* serverPtr) {
  grpcServerPtr = serverPtr;
}


/**
 * Helper function for counting words in a string.
 * Use it for implementing AccumulatorServiceImpl::AddWordCount.
 */
int
AccumulatorServiceImpl::countWords(const std::string& text) {
  std::stringstream stream(text);
  std::string oneWord;
  int wc = 0;
  while (stream >> oneWord) {
    ++wc;
  }
  return wc;
}

//////////////////////////////////////////////////////////////////
// RPC service implementations below
//////////////////////////////////////////////////////////////////

Status
AccumulatorServiceImpl::AddWordCount(ServerContext* context,
    const AddWordCountRequest* request,
    AddWordCountReply* reply) {
  UNUSED(context);

  // Milestone1
  // You may use AccumulatorServiceImpl::countWords().
  // Use wcSum variable to keep track the accumulated word counts.
  int numWords = countWords(request->text());
  reply->set_word_count(numWords);
  wcSum += numWords;
  
  // Milestone 3 - return cumulative word count as well
  reply->set_cummulative_count(wcSum);
  
  return Status::OK;
}

Status
AccumulatorServiceImpl::GetAllWordCount(ServerContext* context,
    const Empty* request,
    GetAllWordCountReply* reply) {
  UNUSED(context);
  UNUSED(request);

  // Milestone1
  reply->set_cummulative_count(wcSum);
  return Status::OK;
}

// Milestone2
Status
AccumulatorServiceImpl::ResetCounter(ServerContext* context, 
    const Empty* request,
    StandardReply* reply) {
  UNUSED(context);
  UNUSED(request);

  wcSum = 0;
  std::string replyMsg("Word counter reset.");
  reply->set_message(replyMsg);

  return Status::OK;
  }
  

Status
AccumulatorServiceImpl::Shutdown(ServerContext* context, const Empty* request,
    StandardReply* reply) {
  UNUSED(context);
  UNUSED(request);

  std::string replyMsg("Shutdown invoked.");
  reply->set_message(replyMsg);

  // Shutdown() must be called from another thread. So, we create a new thread.
  // Don't worry about this complex threading for other RPCs.
  auto shutdownFn = [&](Server* serverPtr) {
    std::cout << "grpcServer shutdown in 3 sec." << std::endl << std::flush;
    std::this_thread::sleep_for (std::chrono::seconds(3));
    serverPtr->Shutdown(); //Wait();
    std::cout << "grpcServer shutdown." << std::endl << std::flush;
  };
  shutdown_thread = std::make_unique<std::thread>(shutdownFn, grpcServerPtr);

  return Status::OK;
}
