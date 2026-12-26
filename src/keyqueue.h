#pragma once
#include <condition_variable>
#include <deque>

// Edges are retained for quick taps, even when down/up arrive between replies.
template <typename T> struct EdgeQueue
{
    std::deque<T> queue;
    T sent = 0;
    ULONGLONG due = 0;
    void reset()
    {
        queue.clear();
        sent = 0;
        due = 0;
    }
    void cancel()
    {
        queue.clear();
        due = 0;
        if (sent)
            queue.push_back(0);
    }
    void push(T buttons)
    {
        if ((queue.empty() ? sent : queue.back()) == buttons)
            return;
        if (queue.size() >= 12)
            cancel();
        queue.push_back(buttons);
    }
    bool ready(ULONGLONG now) const
    {
        return !queue.empty() && now >= due;
    }
    T take(ULONGLONG now)
    {
        if (ready(now))
        {
            auto prior = sent;
            sent = queue.front();
            queue.pop_front();
            due = now + ((sent & ~prior) ? 40 : 20);
        }
        return sent;
    }
};
using KeyQueue = EdgeQueue<uint16_t>;
struct ContactQueue : EdgeQueue<uint32_t>
{
    void update(uint32_t xy)
    {
        if (xy && !queue.empty() && queue.back())
            queue.back() = xy;
        else if (xy && queue.empty() && sent)
            sent = xy;
        else
            push(xy);
    }
};