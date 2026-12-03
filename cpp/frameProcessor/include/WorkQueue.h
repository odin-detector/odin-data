/*
 * WorkQueue.h
 *
 *  Created on: 26 May 2016
 *      Author: gnx91527
 */

#ifndef TOOLS_FILEWRITER_WORKQUEUE_H_
#define TOOLS_FILEWRITER_WORKQUEUE_H_

#include <boost/circular_buffer.hpp>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <type_traits>

#include <iostream>
namespace FrameProcessor {

/** Maximum queue size - to prevent unlimited use of memory **/

/** Thread safe producer consumer work queue.
 *
 * This is a thread safe producer consumer queue for use across multiple threads
 * of execution. Producers can add items to the queue, and consumers block on the
 * arrival of new items. This WorkQueue is used for transfer of Frame objects
 * between plugins. Note that the queue is used for transferring pointers to the
 * Frame objects, and not the Frame objects themselves.
 */
template <typename T, size_t MAX_QUEUE_SIZE = 8> class WorkQueue {
    template <typename Q> class PreAllocatedAllocator {
    public:
        using value_type = Q;

        PreAllocatedAllocator(Q* custom_storage, size_t capacity) :
            storage_(custom_storage),
            capacity_(capacity)
        {
        }

        template <typename U>
        PreAllocatedAllocator(const PreAllocatedAllocator<U>& other) noexcept :
            storage_(reinterpret_cast<Q*>(other.storage_)),
            capacity_(other.capacity_)
        {
        }

        Q* allocate(std::size_t n)
        {
            if (n > capacity_) {
                throw std::bad_alloc();
            }
            return storage_;
        }

        void deallocate(Q* /*p*/, std::size_t /*n*/) noexcept
        {
            // Do nothing: memory lifecycle is managed externally
        }

        template <typename U> struct rebind {
            using other = PreAllocatedAllocator<U>;
        };

        Q* storage_;
        std::size_t capacity_;
    };
    /** memory for circular buffer */
    unsigned char free_list_mem_[(sizeof(T) * MAX_QUEUE_SIZE)];
    /** A custom allocator that conforms to the std::allocator class */
    PreAllocatedAllocator<T> inplace_buffer_alloc_;
    /** Queue (list) of worker items queued for processing */
    boost::circular_buffer<T, PreAllocatedAllocator<T>> m_queue;
    /** Mutex for locking the queue */
    std::mutex m_mutex;
    /** Condition variable for waking up blocked consumer threads when a new item is added to the previously empty queue
     */
    std::condition_variable m_prod_condv;
    /** Condition variable for waking up blocked producer threads when an item is removed from the previously full queue
     */
    std::condition_variable m_cons_condv;

public:
    /** Default Constructor.
     *
     * The constructor initialises the mutex and condition required for the class.
     */
    WorkQueue() :
        inplace_buffer_alloc_(reinterpret_cast<T*>(free_list_mem_), sizeof(free_list_mem_)),
        m_queue(MAX_QUEUE_SIZE, inplace_buffer_alloc_)
    {
    }

    /**
     * Delete copy assignment operator
     */
    WorkQueue& operator=(const WorkQueue&) = delete;

    /**
     * Delete copy constructor
     */
    WorkQueue(const WorkQueue&) = delete;

    /**
     * Delete move assignment operator
     */
    WorkQueue& operator=(WorkQueue*&) = delete;

    /**
     * Delete move constructor
     */
    WorkQueue(WorkQueue&&) = delete;

    /** Destructor.
     */
    ~WorkQueue() = default;

    /** Add an item to the queue.
     *
     * The item is added to the list, and then any threads
     * waiting for notification of a new item are signalled.
     *
     * @param[in] item - the item to add to the queue.
     */
    template <typename Q, typename = typename std::enable_if<std::is_convertible<Q, T>::value>::type> void add(Q&& item)
    {
        std::unique_lock<std::mutex> m_lock { m_mutex };
        m_cons_condv.wait(m_lock, [this] { return m_queue.size() != MAX_QUEUE_SIZE; });
        bool is_empty = m_queue.empty();
        m_queue.push_back(std::forward<Q>(item));
        if (is_empty)
            m_prod_condv.notify_one();
        m_mutex.unlock();
    }

    /** Remove an item from the queue.
     *
     * Calling this method blocks the current thread until a
     * new item is available in the queue. If the queue already
     * has items in it then the first one is returned.
     *
     * @return the first item in the queue.
     */
    T remove()
    {
        static_assert(std::is_nothrow_copy_constructible<T>::value && std::is_nothrow_move_constructible<T>::value);
        std::unique_lock<std::mutex> m_lock { m_mutex };
        m_prod_condv.wait(m_lock, [this] { return !m_queue.empty(); });
        bool is_full = m_queue.size() == MAX_QUEUE_SIZE;
        T item = m_queue.front();
        m_queue.pop_front();
        if (is_full)
            m_cons_condv.notify_one();
        return item;
    }

    void remove(T& src)
    {
        std::unique_lock<std::mutex> m_lock { m_mutex };
        m_prod_condv.wait(m_lock, [this] { return !m_queue.empty(); });
        bool is_full = m_queue.size() == MAX_QUEUE_SIZE;
        src = m_queue.front();
        m_queue.pop_front();
        if (is_full)
            m_cons_condv.notify_one();
    }

    /** Return the size of the queue.
     *
     * @return the size of the queue.
     */
    int size()
    {
        m_mutex.lock();
        int size = m_queue.size();
        m_mutex.unlock();
        return size;
    }

    /**
     * @return the max Queue size
     */
    constexpr typename boost::circular_buffer<T>::size_type max_size()
    {
        return MAX_QUEUE_SIZE;
    }
};

} /* namespace FrameProcessor */

#endif /* TOOLS_FILEWRITER_WORKQUEUE_H_ */
