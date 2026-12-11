#include "service_client.h"

namespace poc {

ServiceClient::ServiceClient(IService& service, int fallback)
    : service_(service), fallback_(fallback), initialized_(false) {}

int ServiceClient::RunBasic(int x) {
    if (!initialized_) {
        service_.Init();
        initialized_ = true;
    }
    return service_.Compute(x);
}

int ServiceClient::FetchWithPtr() {
    int value = 0;
    if (!service_.ReadPtr(&value)) {
        return fallback_;
    }
    return value;
}

int ServiceClient::FetchWithRef() {
    int value = 0;
    if (!service_.ReadRef(value)) {
        return fallback_;
    }
    return value;
}

bool ServiceClient::SendWithRetry(const Request& req, int max_attempts) {
    for (int i = 0; i < max_attempts; ++i) {
        if (service_.Send(req)) {
            return true;
        }
    }
    return false;
}

int ServiceClient::RunOrderedWorkflow(int x) {
    service_.Init();
    initialized_ = true;
    int result = service_.Compute(x);
    service_.Log("done");
    return result;
}

int ServiceClient::RunWithCallback(int x) {
    int captured = -1;
    service_.ProcessAsync(x, [&captured](int result) { captured = result; });
    return captured;
}

int ComputeWithOffset(IService& service, int x, int offset) {
    return service.Compute(x) + offset;
}

}  // namespace poc
