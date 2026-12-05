#pragma once

#include "Controls.h"

#include <earshot/earshot.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace earshot::testing
{
class CaptureBackend;
}

/**
    Onsets from earshot (a snapshot in external/earshot; SNAPSHOT says which
    commit), for Trigger On = Onsets.

    **CoreAudio is touched only when it has to be** (SPEC-marbling.md,
    Triggers). The constructor lists nothing and opens nothing: the menu
    starts as Resolume FFT, System default and spares. The plugin calls
    `EnsureListed()` and `Apply()` from the frame, and only while Trigger On is
    Onsets, so a composition saved with Beat or Manual never reaches CoreAudio,
    whatever its Audio Input says (the host restores parameters after the
    constructor and before the first frame). With MARBLING_NO_DEVICES=1 (set
    by tools/verify.sh and by the harness) nothing is ever listed, looked up
    or opened. matest --coreaudio proves both with an interposer.

    **Resolume's FFT** (element 0, the default): earshot's host fallback gives
    band onsets once a frame, frame-quantised and uncalibrated (earshot's
    INTEGRATING.md). Arena's 64 bins are 375 Hz each, so the lowest band
    (40-160 Hz) is 0.32 of bin 0 and 160-640 Hz takes the rest of it: earshot
    shares each bin between the bands it overlaps (from earshot 0.1.1; 8124191
    gave bin 0 whole to 160-640 Hz, and the lowest band never fired). **A
    device**: earshot's capture, its onsets timed on the audio clock inside the
    frame.

    The device menu follows rubens/spasis: element 0 = 0, element 1 =
    deviceKey( kDefaultDevice ), then each device with deviceKey( name ), then
    "(none)" spares (value 0), kInputSlots in all.
*/
namespace marbling
{

using BackendFactory = std::unique_ptr< earshot::testing::CaptureBackend > ( * )();

struct DeviceSlot
{
	std::string label;///< what the menu shows (30 characters at most)
	std::string name; ///< what selectDevice is given ("" for the host FFT)
	float value;      ///< the element's value: the device key
};

/// MARBLING_NO_DEVICES set (and not "0").
bool DevicesDisabled();

class AudioInput
{
public:
	/// For the harness: every AudioInput constructed afterwards uses this
	/// backend (a scripted device) and lists ITS devices. Never set by the plugin.
	static void SetBackendFactoryForTest( BackendFactory factory );

	AudioInput();
	~AudioInput();

	/// List the devices once, if allowed. True when the slots changed.
	bool EnsureListed();
	const std::vector< DeviceSlot >& Slots() const
	{
		return slots;
	}

	/// The Audio Input value the host stored. Stored only: nothing opens.
	void Want( float value )
	{
		wanted = value;
	}
	/// Open (or close) what is wanted. From the frame, only under Onsets.
	void Apply();
	/// Under Beat or Manual: close a device that is open (nothing if none is).
	void Release();

	/// The host's audio engine rate (FFGL SetSampleRate), the axis of its FFT
	/// bins. Applied when it changes; 0, or a rate no engine runs at, keeps
	/// what earshot has (48 kHz until a host says otherwise).
	void SetHostRate( unsigned int rate );
	/// Analyse this frame. `hostSeconds` is the plugin's clock.
	const earshot::Frame& Update( double hostSeconds, const float* bins, int binCount );
	const earshot::Frame& Frame() const;
	/// Whether earshot's engine has been made (the --construct check).
	bool EngineMadeForTest() const
	{
		return engine != nullptr;
	}
	bool Open() const
	{
		return !applied.empty();
	}

	//-- Harness ------------------------------------------------------------------
	/// Audio as if from a device, without one: earshot's feed().
	void Feed( const float* interleaved, int frames, int rate, int channels );
	/// earshot's negative control for the host path: each bin whole to the
	/// band holding its centre (snapshot 8124191's rule).
	void SetHostCentreOnlyForTest( bool on );
	/// The rate earshot reads the host's bins at.
	double HostRateForTest() const;

private:
	/// earshot's engine, made on first use from the frame, never in the
	/// constructor: its rings, FFTs and analysers are about half a millisecond
	/// of allocation, and Arena deletes a slow prototype mid-instantiateGL
	/// (the fleet's constructor rule).
	earshot::Engine& Engine();
	std::unique_ptr< earshot::Engine > engine;
	BackendFactory factory = nullptr;///< the harness's, as it stood at construction
	std::vector< DeviceSlot > slots;
	std::map< float, std::string > seen;///< every device key met, and its name
	float wanted        = 0.0f;
	std::string applied;///< the name earshot was last given ("" none)
	bool listed         = false;
	bool feeding        = false;
	unsigned int hostRate = 0;///< the last rate handed to earshot, 0 none
};

} // namespace marbling
