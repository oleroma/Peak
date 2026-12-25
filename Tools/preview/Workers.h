// A few threads that share out numbered jobs, for Stage.h.
#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace Preview
{
class Workers
{
public:
	/** The caller works too, so it starts one thread less than asked for. */
	explicit Workers(int count)
	{
		for (int index = 1; index < count; ++index)
		{
			Threads.emplace_back([this, index] { Wait(index); });
		}
	}
	Workers(const Workers&) = delete;
	Workers& operator=(const Workers&) = delete;
	~Workers()
	{
		{
			const std::lock_guard<std::mutex> lock(Door);
			Leaving = true;
			++Round;
		}
		Bell.notify_all();
		for (std::thread& thread : Threads)
		{
			thread.join();
		}
	}
	int Count() const { return static_cast<int>(Threads.size()) + 1; }

	/** Calls work(job, thread) for every job from 0 on and comes back when all are done. */
	void Share(int jobs, const std::function<void(int, int)>& work)
	{
		if (jobs <= 0)
		{
			return;
		}
		{
			const std::lock_guard<std::mutex> lock(Door);
			Work = &work;
			Jobs = jobs;
			Next = 0;
			Busy = static_cast<int>(Threads.size());
			++Round;
		}
		Bell.notify_all();
		Take(0);
		std::unique_lock<std::mutex> lock(Door);
		Done.wait(lock, [this] { return Busy == 0; });
	}

private:
	void Take(int thread)
	{
		for (int job = Next++; job < Jobs; job = Next++)
		{
			(*Work)(job, thread);
		}
	}
	void Wait(int thread)
	{
		int seen = 0;
		for (;;)
		{
			{
				std::unique_lock<std::mutex> lock(Door);
				Bell.wait(lock, [&] { return Round != seen; });
				seen = Round;
				if (Leaving)
				{
					return;
				}
			}
			Take(thread);
			const std::lock_guard<std::mutex> lock(Door);
			if (--Busy == 0)
			{
				Done.notify_one();
			}
		}
	}

	std::vector<std::thread> Threads;
	std::mutex Door;
	std::condition_variable Bell, Done;
	const std::function<void(int, int)>* Work = nullptr;
	std::atomic<int> Next{0};
	int Jobs = 0, Busy = 0, Round = 0;
	bool Leaving = false;
};
}
