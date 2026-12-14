/*
 * IFrameCallback.h
 *
 *  Created on: 1 Jun 2016
 *      Author: gnx91527
 */

#ifndef IFRAMECALLBACK_H_
#define IFRAMECALLBACK_H_

#include <atomic>
#include <boost/shared_ptr.hpp>
#include <functional>
#include <thread>

#include "Frame.h"
#include "WorkQueue.h"
#include "logging.h"

namespace FrameProcessor {
/** Interface to provide producer/consumer base processing of Frame objects.
 *
 * The IFrameCallback class is an (interface) template class that must be
 * subclassed and the callback method overridden for use. It provides a WorkQueue
 * for Frame object pointers that allow plugin chains to be created which can
 * each process the Frame object within their own thread.
 *  @note: stop() and start() should always be called by the SAME thread!
 *        If called by different threads, race conditions WILL occur!
 *        Code refactor needed to call in multiple threads.
 */
template <typename SubClass> class IFrameCallback {
public:
    /** Construct a new IFrameCallback object */
    IFrameCallback() :
        run_ { false }
    {
    }

    ~IFrameCallback() noexcept
    {
        try {
            stop();
        } catch (...) {
            LOG4CXX_ERROR(log4cxx::Logger::getLogger("FP.IFrameCallback"), "Destructor: Thread join failed!");
        }
    }

    WorkQueue<boost::shared_ptr<Frame>>& getWorkQueue()
    {
        return queue_;
    }
    /** Start the worker thread.
     *
     * Check to ensure this object is not already working. If it isn't then
     * create the new worker thread, binding the workerTask method to the thread execution.
     */
    void start()
    {
        if (thread_.joinable()) {
            return;
        }
        // Set the run condition to true
        // the memory order is relaxed BECAUSE the thread has not started
        // C++ Standard guarantees that the value in run_ will be visible before the thread reads it!
        run_.store(true, std::memory_order_relaxed);
        // Now start the worker thread to monitor the queue
        thread_ = std::thread(&IFrameCallback<SubClass>::workerTask, this);
    }
    /** Stop the worker thread.
     * Check this object is working. Set the run_ flag to false and then
     * send an empty Frame pointer to the WorkerQueue object that will result
     * in the thread terminating gracefully. The thread calling stop()
     * will then BLOCK on thread::join() until the Worker thread exists gracefully.
     */
    void stop()
    {
        if (!thread_.joinable()) {
            return;
        }
        // Set the run condition flag to false
        run_.store(false, std::memory_order_release);
        // Now notify the work queue we have finished by adding a nullptr
        queue_.add(boost::shared_ptr<Frame> {});
        thread_.join();
    }

    /** Returns a callback method for it's derived class type.
     *
     * This will be called when registering a callback method.
     *
     * @return std::function<void(boost::shared_ptr<Frame>> objecrt to be registered!
     */
    std::function<void(boost::shared_ptr<Frame>)> callback_func()
    {
        return [derived_ptr = static_cast<SubClass*>(this)](boost::shared_ptr<Frame> frame) {
            derived_ptr->callback(frame);
        };
    }

private:
    /** WorkQueue for Frame object pointers */
    WorkQueue<boost::shared_ptr<Frame>> queue_;
    /** IFrameCallback run flag */
    std::atomic<bool> run_;
    /** Worker queue thread */
    std::thread thread_;
    /** Main thread of execution for this class.
     *
     * The thread executes in a continuous loop until the run_ flag is set to false.
     * The thread blocks on the remove call of the WorkQueue, waiting until a new Frame
     * is available. As soon as a Frame becomes available the remove call returns and this
     * method calls the callback method (which is pure virtual and must be implemented by
     * a subclass).
     */
    void workerTask()
    {
        // Configure logging for this thread
        OdinData::configure_logging_mdc(OdinData::app_path.c_str());
        // Check the queue for messages
        while (run_.load(std::memory_order_acquire)) {
            boost::shared_ptr<Frame> msg = queue_.remove();
            if (msg) {
                // Once we have a message, call the callback
                (static_cast<SubClass*>(this))->callback(msg);
            }
        }
    }
};

} /* namespace FrameProcessor */

#endif /* IFRAMECALLBACK_H_ */
