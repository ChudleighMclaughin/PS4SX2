// SPDX-License-Identifier: GPL-3.0+
// (AI-assisted) GS-owned wall-time measurements; nested scopes are inclusive.
#pragma once

#if defined(PCSX2_PS4_VM_BOOT)
#include "common/Pcsx2Defs.h"
#include "common/Timer.h"

namespace PS4GSProfile
{
	// First nine values match VKOrbisTiming's existing Vulkan call sites.
	enum Kind
	{
		ReuseFence,
		ExplicitWait,
		FenceCounter,
		Acquire,
		Submit,
		Present,
		Idle,
		Pipeline,
		Shader,
		HWDraw,
		VKRender,
		TextureUpdate,
		Readback,
		SWSprite,
		// (AI-assisted) perf-test6: parts of a hardware draw, sampled like HWDraw.
		SetupIA,
		EmulateBlending,
		VKApplyState,
		VKBindPipeline,
		VKUpload,
		VKSendDraw,
		VKBeginPass,
		VKOMSet,
		Count
	};
	constexpr bool IsHot(Kind kind)
	{
		return kind == HWDraw || kind == VKRender || kind == TextureUpdate || kind >= SWSprite;
	}
	struct Counter
	{
		u64 calls = 0, samples = 0;
		Common::Timer::Value elapsed = 0, maximum = 0;
		u32 random = 0x47535035;
	};
	inline Counter counters[Count];
	inline bool enabled = false; // Set before opening GS; thereafter GS is sole owner.
	// (AI-assisted) perf-test47: would a draw thread behind the GS thread have to wait? A sync is a GS memory transfer
	// (write/move) after draws that have not met one yet; a draw thread could run draws/syncs draws per batch.
	inline u64 split_draws = 0, split_transfers = 0, split_syncs = 0, split_draw_mem_writes = 0;
	inline bool split_draw_pending = false;
	inline void SplitTransfer()
	{
		if (!enabled)
			return;
		++split_transfers;
		if (split_draw_pending)
			++split_syncs;
		split_draw_pending = false;
	}
	class Scope
	{
		Counter* m_counter = nullptr;
		Common::Timer::Value m_start = 0;

	public:
		explicit Scope(Kind kind)
		{
			if (!enabled)
				return;
			auto& c = counters[kind];
			++c.calls;
			if (IsHot(kind))
			{
				c.random = c.random * 1664525U + 1013904223U;
				if ((c.random >> 26) != 0) // Time roughly 1/64 hot calls.
					return;
			}
			m_counter = &c;
			m_start = Common::Timer::GetCurrentValue();
		}
		~Scope()
		{
			if (!m_counter)
				return;
			const auto duration = Common::Timer::GetCurrentValue() - m_start;
			++m_counter->samples;
			m_counter->elapsed += duration;
			if (duration > m_counter->maximum)
				m_counter->maximum = duration;
		}
		Scope(const Scope&) = delete;
		Scope& operator=(const Scope&) = delete;
	};
	void LogInterval(double seconds);
} // namespace PS4GSProfile
#define PS4_GS_SCOPE(kind) PS4GSProfile::Scope ps4_gs_scope_(PS4GSProfile::kind)
#define PS4_GS_SPLIT_TRANSFER() PS4GSProfile::SplitTransfer()
#define PS4_GS_SPLIT_DRAW() (PS4GSProfile::enabled ? (void)(++PS4GSProfile::split_draws, PS4GSProfile::split_draw_pending = true) : (void)0)
#define PS4_GS_SPLIT_MEM_WRITE() (PS4GSProfile::enabled ? (void)++PS4GSProfile::split_draw_mem_writes : (void)0)
#else
#define PS4_GS_SPLIT_TRANSFER() ((void)0)
#define PS4_GS_SPLIT_DRAW() ((void)0)
#define PS4_GS_SPLIT_MEM_WRITE() ((void)0)
#define PS4_GS_SCOPE(kind) \
	do \
	{ \
	} while (0)
#endif
