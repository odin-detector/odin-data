/*
 * WorkQueue.h
 *
 *  Created on: 26 May 2016
 *      Author: gnx91527
 */

#ifndef TOOLS_FILEWRITER_WORKQUEUE_H_
#define TOOLS_FILEWRITER_WORKQUEUE_H_

#include <boost/circular_buffer.hpp>
#include <cstddef>
#include <type_traits>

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
template <typename T> class WorkQueue {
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
    static constexpr typename boost::circular_buffer<T>::size_type max_queue_size = 8;
    /** memory for circular buffer */
    unsigned char free_list_mem_[(sizeof(T) * max_queue_size)];
    /** A custom allocator that conforms to the std::allocator class */
    PreAllocatedAllocator<T> inplace_buffer_alloc_;
    /** Queue (list) of worker items queued for processing */
    boost::circular_buffer<T, PreAllocatedAllocator<T>> m_queue;
    /** Mutex for locking the queue */
    pthread_mutex_t m_mutex;
    /** Condition variable for waking up blocked consumer threads when a new item is added to the previously empty queue
     */
    pthread_cond_t m_prod_condv;
    /** Condition variable for waking up blocked producer threads when an item is removed from the previously full queue
     */
    pthread_cond_t m_cons_condv;

public:
    /** Constructor.
     *
     * The constructor initialises the mutex and condition required for the class.
     */
    WorkQueue() :
        inplace_buffer_alloc_(reinterpret_cast<T*>(free_list_mem_), sizeof(free_list_mem_)),
        m_queue(max_queue_size, inplace_buffer_alloc_)
    {
        pthread_mutex_init(&m_mutex, NULL);
        pthread_cond_init(&m_prod_condv, NULL);
        pthread_cond_init(&m_cons_condv, NULL);
    }

    /**
     * Delete copy assignment operator
     */
    WorkQueue& operator=(const WorkQueue&) = delete;

    /** Destructor.
     *
     * The destructor frees resources (mutex and condition).
     */
    ~WorkQueue()
    {
        pthread_mutex_destroy(&m_mutex);
        pthread_cond_destroy(&m_prod_condv);
        pthread_cond_destroy(&m_cons_condv);
    }

    /** Add an item to the queue.
     *
     * The item is added to the list, and then any threads
     * waiting for notification of a new item are signalled.
     *
     * @param[in] item - the item to add to the queue.
     */
    void add(T item, bool ignore_max_limit = false)
    {
        pthread_mutex_lock(&m_mutex);
        if (!ignore_max_limit) {
            while (m_queue.size() >= max_queue_size) {
                pthread_cond_wait(&m_cons_condv, &m_mutex);
            }
        }
        bool is_empty = m_queue.empty();
        m_queue.push_back(std::move(item));
        if (is_empty)
            pthread_cond_signal(&m_prod_condv);
        pthread_mutex_unlock(&m_mutex);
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
        pthread_mutex_lock(&m_mutex);
        while (m_queue.empty()) {
            pthread_cond_wait(&m_prod_condv, &m_mutex);
        }
        bool is_full = m_queue.size() == max_queue_size;
        T item = m_queue.front();
        m_queue.pop_front();
        if (is_full)
            pthread_cond_signal(&m_cons_condv);
        pthread_mutex_unlock(&m_mutex);
        return item;
    }

    void remove(T& src)
    {
        pthread_mutex_lock(&m_mutex);
        while (m_queue.size() == 0) {
            pthread_cond_wait(&m_prod_condv, &m_mutex);
        }
        bool is_full = m_queue.size() == max_queue_size;
        src = m_queue.front();
        m_queue.pop_front();
        if (is_full)
            pthread_cond_signal(&m_cons_condv);
        pthread_mutex_unlock(&m_mutex);
    }

    /** Return the size of the queue.
     *
     * @return the size of the queue.
     */
    int size()
    {
        pthread_mutex_lock(&m_mutex);
        int size = m_queue.size();
        pthread_mutex_unlock(&m_mutex);
        return size;
    }

    /**
     * @return the max Queue size
     */
    constexpr typename boost::circular_buffer<T>::size_type max_size()
    {
        return max_queue_size;
    }
};

} /* namespace FrameProcessor */

#endif /* TOOLS_FILEWRITER_WORKQUEUE_H_ */
