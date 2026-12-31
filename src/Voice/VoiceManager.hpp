//
//  VoiceModuleManager.hpp
//
//  Created by Eric Kampman on 4/13/25.
//

#ifndef VoiceModuleManager_h
#define VoiceModuleManager_h

#include <vector>
#include <memory>
#include "pm_compat.h"
#include "pm_midi.h"

#include "ModuleFactory.hpp"
#include "Voice.hpp"
#include "FadeOut.hpp"
#include "PitchConverter.hpp"
#include "ModuleSharedState.hpp"
#include "ConnectionCommandQueue.hpp"


#define LOG_VM(fmt, ...) \
    if (VoiceManager::loggingEnabled) \
        os_log_with_type(logVoiceManager, OS_LOG_TYPE_INFO, fmt, ##__VA_ARGS__)

constexpr size_t MAX_VOICES = 32;

class VoiceManager {
public:
	static constexpr size_t MaxVoices = MAX_VOICES;
		
	VoiceManager(const VoiceManager&) = delete;
	VoiceManager& operator=(const VoiceManager&) = delete;

	// Optionally allow moves if needed
//	VoiceManager(VoiceManager&&) = default;
//	VoiceManager& operator=(VoiceManager&&) = default;

	// ModuleFactory owns blockSize, sampleRate, but
	// putting ModuleFactory in the kernel was problematic.
	VoiceManager(double sampleRate = DEFAULT_SAMPLE_RATE,
                 uint32_t blockSize = MODULE_BUFF_SIZE);
	
	void initialize(double sampleRate);
	void initializeVoices(PitchConverter *pitchConverter);
    
    void reset();
    void clearFadeOut() { fadeOut.clear(); }   // for a caller that fades its own output after a reset

private:
	void initializeModules(Voice& voice, PitchConverter *pitchConverter);
	void buildDefaultPatch(Voice& voice);

public:
	// MIDI Routing
	void handleMIDIMessage(const pm::UmpMessage& message);
	// to have VoiceManager choose the best Voice, use the below for noteOn.
	void noteOn(const pm::UmpMessage& msg);
	void noteOff(const pm::UmpMessage& msg);
	void allNotesOff();
    // The key of the sounding note that carries this host note id, or -1: for CLAP note
    // expressions that name only the id. Audio thread, like handleMIDIMessage.
    int keyForNoteId(int32_t noteId);
    // Whether any voice still holds this note-on (see VoiceStateManager::holdsNote). The plugin
    // reports CLAP_EVENT_NOTE_END for a host note once this turns false. Audio thread.
    bool holdsNote(const pm::UmpMessage& noteOn);
    void panic();

    // Sustain pedal
    void handleSustainPedalChange(bool newState);

    bool freeRunning();
    
    Module *getModule(AUParameterAddress paramAddress);
    // called from VoiceManagerBridge.
    void connectModules(uint64_t upstreamID, uint64_t downstreamID, AUParameterAddress inputAddress);
    void disconnectModule(uint64_t moduleID, int portID);

    // Point a destination mod-input at a source module's output (or disconnect if source == 0).
    // Clears whatever was on the input, then connects the new source, on all voices.
    void setModSource(AUParameterAddress destInput, AUParameterAddress source);

	// DSP block processing
    void process(uint32_t frameCount, float *left, float *right);
//	void process(uint32_t frameCount);
    
    // Parameters
    
    /* voice manager-specific params */
    uint32_t activeCount();
    AUValue voiceManagerParamAtIndex(size_t index);
    AUValue voiceManagerParamByEnum(NSUInteger paramEnum);
    void setVoiceManagerParameter(AUParameterAddress address, AUValue value);

    /* module params */
    void setParameter(AUParameterAddress address, AUValue value);
    AUValue getParameter(AUParameterAddress address);
    void clearInput(AUParameterAddress address);
    
    void updateSampleRate(double newSampleRate);
//    bool isVoiceManagerModule(AUParameterAddress address);

    // Host transport (DAW tempo/beat/play) — plugin.cpp pushes this each block from
    // process->transport; the struct is wired by-pointer onto every module at init,
    // so per-block updates just mutate the shared struct (see wireHostTransport()).
    void setHostTransport(double bpm, double beatPos, bool playing, bool hasTempo, bool hasBeats) {
        mTransport.bpm      = bpm;
        mTransport.beatPos  = beatPos;
        mTransport.playing  = playing;
        mTransport.hasTempo = hasTempo;
        mTransport.hasBeats = hasBeats;
    }

private:
	std::unique_ptr<ModuleFactory> moduleFactory;
    std::unique_ptr<Voice> referenceVoice;
	std::vector<std::unique_ptr<Voice>> voices;
	uint64_t voiceIdCounter = 0;

    PitchConverter pitchConverter;
    ModuleSharedStateRegistry sharedStateRegistry;   // per-placed-module cross-voice state

    float params[MODULE_MAX_PARAMS] = {};    // MIDI and global? Zeroed: a param nobody sets reads 0, not garbage

    TransportInfo mTransport;   // host tempo/beat/play, shared by-pointer with all modules
    void wireHostTransport();           // point every module's hostTransport at mTransport (call once, post-init)

    static bool loggingEnabled;

    // Pitch 7.25 kept per key (group, channel, note), as M2-104 makes it: a tuning table. Set by a
    // Pitch 7.25 (not a CLAP tuning expression, which is its note's only), cleared by Per-Note
    // Management Reset, sent again after each plain note-on of the key (retuneNoteOn). Kept across
    // reset(), like RPN 0 and RC 7: a controller may send its tuning once. Not saved.
    static constexpr size_t kKeys = 16 * 16 * 128;
    std::vector<uint32_t> keyTuning = std::vector<uint32_t>(kKeys, 0);   // Q7.25 semitones
    std::vector<uint8_t>  keyTuned  = std::vector<uint8_t>(kKeys, 0);
    static size_t keyIndex(const pm::UmpMessage& m) {
        return (size_t(m.group & 0x0F) * 16 + (m.channel & 0x0F)) * 128 + (m.note & 0x7F);
    }
    void retuneNoteOn(const pm::UmpMessage& on);
    void sendToVoices(const pm::UmpMessage& message);

    // Sustain pedal state
    bool sustainPedalActive = false;
    std::vector<uint32_t> pedalSustainedVoiceIDs;   // voice IDs with deferred NoteOff

    // Lock-free SPSC queue: main thread posts connection commands,
    // render thread drains them at the top of process().
    ConnectionCommandQueue<1024> commandQueue;
    void drainCommandQueue();

	void releaseAllNotes(Voice& voice);
	void releaseNotesOnChannel(Voice& voice, uint8_t group, uint8_t channel);
	void dropPedalSustain(Voice& voice);
	FadeOut fadeOut;                  // smooths the cut when voices are silenced at once
	void fadeOutVoice(Voice& voice);  // call before silencing it
	void resetSoundModules(Voice& voice);
	void processVoices(uint32_t frameCount, float *left, float *right);
	void advanceSteal(Voice& voice);
	// Channel mode messages, per MIDI: they act on the channel (and group) they arrive on.
	void allNotesOffOnChannel(uint8_t group, uint8_t channel);   // CC 123
	void allSoundOffOnChannel(uint8_t group, uint8_t channel);   // CC 120
	Voice* findFreeVoice();
	Voice* stealVoice(const pm::UmpMessage& msg);
	Voice* longestWaitingVoice();
	Voice* findVoiceForMessage(const pm::UmpMessage& msg);
    Voice* oldestVoice();
    Voice* lowestVoice();
    Voice* highestVoice();
    Voice* closest(const pm::UmpMessage& msg);
    Voice* furthest(const pm::UmpMessage& msg);
};

#endif /* VoiceModuleManager_h */
