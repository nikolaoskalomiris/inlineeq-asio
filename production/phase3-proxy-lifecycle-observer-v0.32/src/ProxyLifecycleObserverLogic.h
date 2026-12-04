#pragma once
#include <cstdint>
namespace InlineEqLifecycleObserver {
struct HostOutputReadyClassification {
    bool semanticInside=false, semanticOutside=false, observerHostCallbackActive=false;
    bool sameCallbackThread=false, otherThread=false, pendingAlreadyTrue=false;
};
inline HostOutputReadyClassification classifyHostOutputReady(
    bool semanticInside, std::uint64_t observerDepth,
    std::uint32_t callerTid, std::uint32_t activeTid, bool pendingAlreadyTrue) {
    HostOutputReadyClassification r{};
    r.semanticInside=semanticInside; r.semanticOutside=!semanticInside;
    r.observerHostCallbackActive=observerDepth!=0;
    r.sameCallbackThread=r.observerHostCallbackActive&&activeTid!=0&&callerTid==activeTid;
    r.otherThread=r.observerHostCallbackActive&&activeTid!=0&&callerTid!=activeTid;
    r.pendingAlreadyTrue=pendingAlreadyTrue; return r;
}
enum class BackendOutputReadyRoute { DeferredAfterEq, DirectOutsideHostCallback };
struct BackendOutputReadyClassification {
    bool deferredAfterEq=false, directOutsideHostCallback=false;
    bool aseOk=false, aseNotPresent=false, other=false;
};
inline BackendOutputReadyClassification classifyBackendOutputReady(
    BackendOutputReadyRoute route,long result,long aseOk,long aseNotPresent) {
    BackendOutputReadyClassification r{};
    r.deferredAfterEq=route==BackendOutputReadyRoute::DeferredAfterEq;
    r.directOutsideHostCallback=route==BackendOutputReadyRoute::DirectOutsideHostCallback;
    r.aseOk=result==aseOk; r.aseNotPresent=result==aseNotPresent;
    r.other=!r.aseOk&&!r.aseNotPresent; return r;
}
} // namespace InlineEqLifecycleObserver
