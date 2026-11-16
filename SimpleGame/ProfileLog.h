#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <vector>

// Optional performance JSON; enable with SIMPLEGAME_PROFILE_LOG=1 before launch.
class ProfileLog
{
public:
	using Clock = std::chrono::steady_clock;

	class Scope
	{
	public:
		explicit Scope(const char* name) : m_Name(name), m_Start(ProfileLog::Get().Enabled() ? Clock::now() : Clock::time_point()) {}
		~Scope()
		{
			if (ProfileLog::Get().Enabled())
			{
				ProfileLog::Get().Cpu(m_Name, ProfileLog::Milliseconds(m_Start, Clock::now()));
			}
		}
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;

	private:
		const char* m_Name;
		Clock::time_point m_Start;
	};

	static ProfileLog& Get()
	{
		static ProfileLog log;
		return log;
	}

	static double Milliseconds(Clock::time_point start, Clock::time_point end)
	{
		return std::chrono::duration<double, std::milli>(end - start).count();
	}

	bool Enabled() const { return m_Enabled; }
	void Cpu(const char* name, double milliseconds)
	{
		if (m_Enabled)
		{
			m_Cpu[name].Add(milliseconds);
		}
	}
	void Gpu(const char* name, double milliseconds)
	{
		if (m_Enabled)
		{
			m_Gpu[name].Add(milliseconds);
		}
	}
	void Gauge(const char* name, double value)
	{
		if (m_Enabled)
		{
			m_Gauges[name].Add(value);
		}
	}
	void Count(const char* name, std::uint64_t amount = 1)
	{
		if (m_Enabled)
		{
			m_Counters[name] += amount;
		}
	}

	void EndFrame()
	{
		if (!m_Enabled)
		{
			return;
		}
		++m_Frames;
		Clock::time_point now = Clock::now();
		double seconds = std::chrono::duration<double>(now - m_Start).count();
		if (seconds < 1.0)
		{
			return;
		}
		Clock::time_point writeStart = Clock::now();
		std::cout << std::fixed << std::setprecision(3)
			<< "{\"schema\":\"simplegame.profile.v1\",\"window_index\":" << m_WindowIndex
			<< ",\"uptime_s\":" << std::chrono::duration<double>(now - m_SessionStart).count()
			<< ",\"window_s\":" << seconds
			<< ",\"frames\":" << m_Frames
			<< ",\"fps\":" << m_Frames / seconds << ",\"cpu_ms\":";
		WriteSamples(m_Cpu);
		std::cout << ",\"gpu_ms\":";
		WriteSamples(m_Gpu);
		std::cout << ",\"gauges\":";
		WriteSamples(m_Gauges);
		std::cout << ",\"counters\":{";
		bool first = true;
		for (const auto& counter : m_Counters)
		{
			if (!first)
			{
				std::cout << ',';
			}
			first = false;
			WriteString(counter.first);
			std::cout << ':' << counter.second;
		}
		std::cout << "}}" << std::endl;
		m_Cpu.clear();
		m_Gpu.clear();
		m_Gauges.clear();
		m_Counters.clear();
		m_Frames = 0;
		++m_WindowIndex;
		m_Start = Clock::now();
		Cpu("profile.write", Milliseconds(writeStart, m_Start));
	}

private:
	struct Samples
	{
		double m_Total = 0;
		std::vector<double> m_Values;

		void Add(double value)
		{
			m_Total += value;
			m_Values.push_back(value);
		}
	};

	static void WriteString(const std::string& value)
	{
		std::cout << '"';
		for (unsigned char character : value)
		{
			if (character == '"' || character == '\\')
			{
				std::cout << '\\' << character;
			}
			else if (character < 0x20)
			{
				const char* hex = "0123456789abcdef";
				std::cout << "\\u00" << hex[character >> 4] << hex[character & 15];
			}
			else
			{
				std::cout << character;
			}
		}
		std::cout << '"';
	}

	static void WriteSamples(std::map<std::string, Samples>& samples)
	{
		std::cout << '{';
		bool first = true;
		for (auto& item : samples)
		{
			if (!first)
			{
				std::cout << ',';
			}
			first = false;
			std::vector<double>& values = item.second.m_Values;
			std::sort(values.begin(), values.end());
			size_t last = values.size() - 1;
			size_t p95 = (values.size() * 95 + 99) / 100 - 1;
			WriteString(item.first);
			std::cout << ":{\"avg\":" << item.second.m_Total / values.size()
				<< ",\"p95\":" << values[p95]
				<< ",\"max\":" << values[last]
				<< ",\"samples\":" << values.size() << '}';
		}
		std::cout << '}';
	}

	ProfileLog() : m_SessionStart(Clock::now()), m_Start(m_SessionStart)
	{
		char value[2] = {};
		size_t length = 0;
		m_Enabled = getenv_s(&length, value, sizeof(value), "SIMPLEGAME_PROFILE_LOG") == 0 && value[0] == '1';
	}
	bool m_Enabled = false;
	Clock::time_point m_SessionStart;
	Clock::time_point m_Start;
	unsigned int m_WindowIndex = 0;
	unsigned int m_Frames = 0;
	std::map<std::string, Samples> m_Cpu;
	std::map<std::string, Samples> m_Gpu;
	std::map<std::string, Samples> m_Gauges;
	std::map<std::string, std::uint64_t> m_Counters;
};
