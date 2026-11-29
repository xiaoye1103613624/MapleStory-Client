#pragma once

#include <fstream>
#include <string>

// 发布版（Release/NDEBUG）下 LOG(...)=void(0)，关键取证日志全部丢失。
// 本 helper 绕过日志级别，直接写 exe 同目录的 diag_trace.log，供真机取证。
// 只在需要定位的链路显式调用；定位完成后删除调用点（保留 helper 无害）。
namespace diag
{
	inline void trace(const std::string& line)
	{
		static std::ofstream f("E:\\MXD\\BeiDou-Client-xy\\diag_trace.log", std::ios::app);
		if (f.is_open())
		{
			f << line << std::endl;
			f.flush();
		}
	}
}
