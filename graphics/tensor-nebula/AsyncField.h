#pragma once

#include "TensorField.h"

#include <oneapi/tbb/task_arena.h>
#include <oneapi/tbb/task_group.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace tensor_nebula {

/**
\brief Calculates immutable xtensor frames in the managed oneTBB scheduler.
\details A oneTBB task_group processes only the newest pending request; obsolete
   unstarted revisions are replaced. A bounded task_arena reserves execution
   capacity for SDL and software Mesa. No task calls OpenGL or ImGui.
\note Destruction joins pending oneTBB tasks before any associated GL context.
*/
class AsyncField final {
   struct Request {
      FieldSettings theSettings;
      std::uint64_t uRevision {};
   };

public:
   struct CompletedFrame {
      std::shared_ptr<TensorField<float> const> pField;
      FieldSettings theSettings;
      std::uint64_t uRevision {};
   };

private:
   mutable std::mutex theMutex;
   std::optional<Request> thePending;
   std::optional<CompletedFrame> theCompleted;
   std::exception_ptr pFailure;
   std::uint64_t uRequested {};
   std::uint64_t uCompleted {};
   bool bScheduled {};
   bool bStopping {};
   // Bound the active numerical workload and reserve other cores for UI/Mesa.
   oneapi::tbb::task_arena theArena {
      std::max(1,std::min(6,oneapi::tbb::this_task_arena::max_concurrency()-2))
   };
   oneapi::tbb::task_group theTasks;

   /**
   \brief Processes coalesced requests on an active oneTBB worker.
   \details Drops obsolete unstarted work and publishes immutable snapshots.
   \returns Nothing.
   \throw Nothing; exceptions are stored and forwarded to the UI.
   */
   void Run() noexcept {
      while(true) {
         Request theRequest;
         {
            std::scoped_lock theLock {theMutex};
            if(bStopping || !thePending) {
               bScheduled=false;
               return;
            }
            theRequest=*thePending;
            thePending.reset();
         }
         try {
            std::shared_ptr<TensorField<float>> pNew=
               std::make_shared<TensorField<float>>();
            pNew->Compute(theRequest.theSettings);
            {
               std::scoped_lock theLock {theMutex};
               if(!bStopping) {
                  theCompleted=CompletedFrame {
                     std::move(pNew),theRequest.theSettings,theRequest.uRevision
                  };
                  uCompleted=theRequest.uRevision;
                  pFailure=nullptr;
               }
            }
         }
         catch(...) {
            std::scoped_lock theLock {theMutex};
            if(!bStopping && theRequest.uRevision==uRequested) {
               pFailure=std::current_exception();
               uCompleted=theRequest.uRevision;
            }
         }
      }
   }

public:
   /**
   \brief Creates the numerical work scheduler without a dedicated std thread.
   \details A task is enqueued only when a request actually arrives.
   \throw std::exception If oneTBB cannot create its task context.
   */
   AsyncField()=default;
   AsyncField(AsyncField const&)=delete;
   AsyncField& operator=(AsyncField const&)=delete;

   /**
   \brief Stops submitting work and joins all oneTBB tasks.
   \details Does not call SDL, ImGui or OpenGL.
   \throw Nothing intentionally.
   */
   ~AsyncField() {
      {
         std::scoped_lock theLock {theMutex};
         bStopping=true;
         thePending.reset();
      }
      try {
         theTasks.wait();
      }
      catch(...) {
      }
   }

   /**
   \brief Replaces an obsolete numerical request without blocking the UI.
   \details Schedules at most one draining oneTBB task at a time.
   \param theSettings Immutable numerical input settings.
   \returns Monotonically increasing request revision.
   \throw std::exception If oneTBB rejects task submission.
   \post Only the latest request not yet started remains queued.
   */
   [[nodiscard]] std::uint64_t RequestFrame(FieldSettings const& theSettings) {
      bool bStart=false;
      std::uint64_t uRevision {};
      {
         std::scoped_lock theLock {theMutex};
         if(bStopping)
            return uRequested;
         uRevision=++uRequested;
         thePending=Request {theSettings,uRevision};
         if(!bScheduled) {
            bScheduled=true;
            bStart=true;
         }
      }
      if(bStart) {
         try {
            theArena.execute([this] {
               theTasks.run([this] { Run(); });
            });
         }
         catch(...) {
            std::scoped_lock theLock {theMutex};
            bScheduled=false;
            pFailure=std::current_exception();
            throw;
         }
      }
      return uRevision;
   }

   /**
   \brief Takes an immutable completed numerical frame, if available.
   \details GPU upload remains outside the mutex on the UI GL context.
   \returns The latest numerical snapshot or an empty optional.
   \throw std::exception Relays a task failure to the caller.
   */
   [[nodiscard]] std::optional<CompletedFrame> TakeCompleted() {
      std::exception_ptr pError;
      std::optional<CompletedFrame> theResult;
      {
         std::scoped_lock theLock {theMutex};
         pError=std::exchange(pFailure,nullptr);
         theResult=std::move(theCompleted);
         theCompleted.reset();
      }
      if(pError)std::rethrow_exception(pError);
      return theResult;
   }

   /**
   \brief Reports current request and completion revisions.
   \returns Current requested and completed revision IDs.
   \throw std::system_error On an unexpected mutex failure.
   */
   [[nodiscard]] std::pair<std::uint64_t,std::uint64_t> Revisions() const {
      std::scoped_lock theLock {theMutex};
      return {uRequested,uCompleted};
   }
};

} // namespace tensor_nebula
