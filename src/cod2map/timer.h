#ifndef TIMER_H
#define TIMER_H

#include <windows.h>
#include <mmsystem.h>

class Timer
{
public:
	DWORD m_start;
	DWORD m_total;

	void Reset();
	void Start();
	void Stop();
};

inline void Timer::Reset()
{
	m_total = 0;
}

inline void Timer::Start()
{
	m_start = timeGetTime();
}

inline void Timer::Stop()
{
	DWORD now = timeGetTime();
	m_total += now - m_start;
}

#endif
