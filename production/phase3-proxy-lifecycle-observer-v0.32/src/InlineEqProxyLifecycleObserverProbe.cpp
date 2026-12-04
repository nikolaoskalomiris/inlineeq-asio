#include "ProxyLifecycleObserverLogic.h"
#include <cstdlib>
#include <iostream>
namespace {
bool req(bool c,const char* n){if(!c){std::cerr<<n<<"=FAIL\n";return false;}std::cout<<n<<"=PASS\n";return true;}
}
int main(){
 using namespace InlineEqLifecycleObserver; bool ok=true;
 auto a=classifyHostOutputReady(true,1,42,42,false);
 ok&=req(a.semanticInside&&!a.semanticOutside&&a.observerHostCallbackActive&&a.sameCallbackThread&&!a.otherThread&&!a.pendingAlreadyTrue,"INSIDE_CALLBACK_CLASSIFICATION");
 auto b=classifyHostOutputReady(false,0,42,0,false);
 ok&=req(!b.semanticInside&&b.semanticOutside&&!b.observerHostCallbackActive&&!b.sameCallbackThread&&!b.otherThread,"OUTSIDE_CALLBACK_CLASSIFICATION");
 auto c=classifyHostOutputReady(true,1,42,42,true);
 ok&=req(c.semanticInside&&c.sameCallbackThread&&c.pendingAlreadyTrue,"DUPLICATE_INSIDE_CLASSIFICATION");
 auto d=classifyHostOutputReady(true,1,99,42,false);
 ok&=req(d.semanticInside&&d.observerHostCallbackActive&&!d.sameCallbackThread&&d.otherThread,"CROSS_THREAD_CLASSIFICATION");
 auto e=classifyHostOutputReady(false,1,42,42,false);
 ok&=req(e.semanticOutside&&e.observerHostCallbackActive&&e.sameCallbackThread,"SEMANTIC_DEPTH_MISMATCH_CLASSIFICATION");
 constexpr long K=0,N=-1000;
 auto f=classifyBackendOutputReady(BackendOutputReadyRoute::DeferredAfterEq,K,K,N);
 ok&=req(f.deferredAfterEq&&!f.directOutsideHostCallback&&f.aseOk&&!f.aseNotPresent&&!f.other,"DEFERRED_BACKEND_RESULT_CLASSIFICATION");
 auto g=classifyBackendOutputReady(BackendOutputReadyRoute::DirectOutsideHostCallback,N,K,N);
 ok&=req(!g.deferredAfterEq&&g.directOutsideHostCallback&&!g.aseOk&&g.aseNotPresent&&!g.other,"DIRECT_BACKEND_RESULT_CLASSIFICATION");
 auto h=classifyBackendOutputReady(BackendOutputReadyRoute::DeferredAfterEq,123,K,N);
 ok&=req(h.other,"OTHER_BACKEND_RESULT_CLASSIFICATION");
 if(!ok)return EXIT_FAILURE; std::cout<<"PROXY_LIFECYCLE_OBSERVER_LOGIC=PASS\n"; return EXIT_SUCCESS;
}
