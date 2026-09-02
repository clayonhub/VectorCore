#include "db.hpp"
#include "vector.grpc.pb.h"
#include <grpcpp/grpcpp.h>
#include <signal.h>
#include <thread>
class Server : public vc::Engine::Service {
  DB db{getenv("DATA_DIR") ? getenv("DATA_DIR") : "data"};
  grpc::Status call(string op, grpc::ServerContext *ctx, const vc::Payload *in,
                    vc::Payload *out) {
    using namespace grpc;
    if (ctx->IsCancelled())
      return Status::CANCELLED;
    try {
      auto result = db.run(op, J::parse(in->json()));
      out->set_json(result.dump());
      return Status::OK;
    } catch (Missing &) {
      return {StatusCode::NOT_FOUND, "missing"};
    } catch (Conflict &) {
      return {StatusCode::ALREADY_EXISTS, "exists"};
    } catch (J::exception &) {
      return {StatusCode::INVALID_ARGUMENT, "json"};
    } catch (invalid_argument &) {
      return {StatusCode::INVALID_ARGUMENT, "input"};
    } catch (...) {
      return {StatusCode::INTERNAL, "storage"};
    }
  }
  grpc::Status CreateCollection(grpc::ServerContext *c, const vc::Payload *i,
                                vc::Payload *o) override {
    return call("CreateCollection", c, i, o);
  }
  grpc::Status DeleteCollection(grpc::ServerContext *c, const vc::Payload *i,
                                vc::Payload *o) override {
    return call("DeleteCollection", c, i, o);
  }
  grpc::Status ListCollections(grpc::ServerContext *c, const vc::Payload *i,
                               vc::Payload *o) override {
    return call("ListCollections", c, i, o);
  }
  grpc::Status Insert(grpc::ServerContext *c, const vc::Payload *i,
                      vc::Payload *o) override {
    return call("Insert", c, i, o);
  }
  grpc::Status Upsert(grpc::ServerContext *c, const vc::Payload *i,
                      vc::Payload *o) override {
    return call("Upsert", c, i, o);
  }
  grpc::Status BatchUpsert(grpc::ServerContext *c, const vc::Payload *i,
                           vc::Payload *o) override {
    return call("BatchUpsert", c, i, o);
  }
  grpc::Status GetVector(grpc::ServerContext *c, const vc::Payload *i,
                         vc::Payload *o) override {
    return call("GetVector", c, i, o);
  }
  grpc::Status DeleteVector(grpc::ServerContext *c, const vc::Payload *i,
                            vc::Payload *o) override {
    return call("DeleteVector", c, i, o);
  }
  grpc::Status Search(grpc::ServerContext *c, const vc::Payload *i,
                      vc::Payload *o) override {
    return call("Search", c, i, o);
  }
  grpc::Status GetCollectionStats(grpc::ServerContext *c, const vc::Payload *i,
                                  vc::Payload *o) override {
    return call("GetCollectionStats", c, i, o);
  }
  grpc::Status HealthCheck(grpc::ServerContext *c, const vc::Payload *i,
                           vc::Payload *o) override {
    return call("HealthCheck", c, i, o);
  }
};
int main(int argc, char **) {
  if (argc > 1) {
    auto s = vc::Engine::NewStub(grpc::CreateChannel(
        "localhost:50051", grpc::InsecureChannelCredentials()));
    grpc::ClientContext ctx;
    ctx.set_deadline(chrono::system_clock::now() + chrono::seconds(2));
    vc::Payload i, o;
    i.set_json("{}");
    return !s->HealthCheck(&ctx, i, &o).ok();
  }
  sigset_t signals;
  sigemptyset(&signals);
  sigaddset(&signals, SIGTERM);
  sigaddset(&signals, SIGINT);
  pthread_sigmask(SIG_BLOCK, &signals, nullptr);
  Server service;
  grpc::ServerBuilder b;
  b.AddListeningPort("0.0.0.0:50051", grpc::InsecureServerCredentials());
  b.RegisterService(&service);
  grpc::ResourceQuota quota;
  quota.SetMaxThreads(48);
  b.SetResourceQuota(quota);
  auto server = b.BuildAndStart();
  if (!server)
    return 1;
  int sig;
  sigwait(&signals, &sig);
  server->Shutdown();
}
