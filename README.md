# Jarvis voice input

An offline-first C++17 voice-input core for embedding in Jarvis. The repository
started empty, so this first increment defines the module boundaries, bounded
audio storage, configuration validation, state machine, pipeline coordinator,
and fake-backed tests. It does **not** yet capture a physical microphone or
ship wake-word, VAD, or Whisper model adapters.

## Current status

| Capability | Status |
| --- | --- |
| Pipeline interfaces and voice-session state machine | Implemented |
| Bounded single-producer/single-consumer audio ring | Implemented |
| Config values and validation | Implemented; host config parser is not present |
| Wake-frame pre-roll and silence-based end of speech | Implemented in coordinator |
| Event Bus integration | Adapter interface only; no Jarvis Event Bus exists in this repo yet |
| Microphone capture | Implemented with vendored miniaudio; device testing is hardware-dependent |
| Wake-word inference | Native sherpa-onnx adapter available behind an optional SDK/model build; not enabled by default |
| VAD inference | Interface only |
| Whisper transcription and language detection | Interface only |
| Hardware/model integration tests | Not available yet |

No audio or model data is uploaded. Keep implementations local and obtain
model files separately. Transcribed commands should still pass Jarvis's normal
authorization and confirmation checks before consequential actions.

## Build and run tests

Requires CMake 3.20+ and a C++17 compiler.

```powershell
cmake -S . -B build -DJARVIS_VOICE_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The core tests use fake wake, VAD, recognizer, and event-sink components; they
do not prove real microphone or model behavior. The microphone adapter is
compiled into the library, but must be exercised with a real input device.

### Check a real microphone

Build the optional probe and run a five-second input-level check. It prints sample count, peak, and RMS only; it does not save audio. First list the input device names, then pass the exact microphone name as the argument. Omitting the name selects the OS default input.

~~~powershell
cmake -S . -B build -DJARVIS_VOICE_BUILD_MIC_PROBE=ON
cmake --build build --config Release --target jarvis_mic_probe
./build/Release/jarvis_mic_probe.exe --list-devices
./build/Release/jarvis_mic_probe.exe "Microphone device name"
~~~

For MinGW Makefiles, the executable is at build/jarvis_mic_probe.exe.

## Architecture

The host creates a `VoiceInputManager` on a dedicated worker thread and
provides implementations of `IWakeWordDetector`,
`IVoiceActivityDetector`, `ISpeechRecognizer`, and `IVoiceEventSink`.
Use `MiniaudioAudioCapture` for the microphone adapter, or provide a different
`IAudioCapture` implementation.
The event sink is where an existing Jarvis Event Bus adapter should publish
state, errors, and recognized text. The interfaces keep this subsystem
independent of any not-yet-present Jarvis Core, GUI, logger, or configuration
framework.

The state path is:

```text
STOPPED -> IDLE -> WAKE_DETECTED -> LISTENING -> PROCESSING
                                      |              |
                                      +-> IDLE       +-> COMMAND_READY -> RESPONDING -> IDLE
Any active state -> ERROR; ERROR -> IDLE or STOPPED
```

The wake detector's triggering frame is retained as the start of the utterance
so speech immediately after “Hey Jarvis” is not discarded. The recognizer is
called synchronously by `run()`; therefore `run()` must never execute on the
UI thread. `IAudioCapture::read` should use a bounded timeout so shutdown can
complete promptly. The host should display the listening indicator in response
to state events.

### Module responsibilities

- `AudioBuffer`: bounded SPSC float sample ring; reports dropped samples.
- `MiniaudioAudioCapture`: local microphone input as 16 kHz mono float frames;
  device selection matches the exact name returned by miniaudio.
- `IAudioCapture`: device start/read/stop contract.
- `IWakeWordDetector`: local wake phrase scoring and reset.
- `IVoiceActivityDetector`: per-frame speech decision.
- `ISpeechRecognizer`: transcription and detected-language result.
- `VoiceSession`: state transitions, utterance samples, and silence timing.
- `VoiceInputManager`: pipeline lifecycle, pre-roll, timeout, error cleanup,
  and event callbacks.

## Backend choices for the next integration phase

- **Speech recognition:** whisper.cpp is a practical native C/C++ backend and
  supports multilingual Whisper models. Its software is MIT licensed. Start
  with CPU inference; GPU support should remain optional and must be measured
  against the target Windows toolchain. [whisper.cpp](https://github.com/ggml-org/whisper.cpp)
- **Wake word:** sherpa-onnx has a native C++ open-vocabulary keyword spotting
  path, which avoids a Python process and lets “Hey Jarvis” be configured as a
  phrase. A native adapter is available behind the optional build flag below.
  Its KWS model and decoding behavior still need testing with the chosen
  pronunciation and microphone. [KWS guide](https://k2-fsa.github.io/sherpa/onnx/kws/index.html)
- **Alternative wake model:** openWakeWord offers a “Hey Jarvis” model but its
  runtime is Python-oriented. The model page currently lists personal/non-
  commercial terms, so check the exact model license before redistribution or
  commercial use. It is not bundled here. [Model details](https://openwakeword.com/library/4365)
- **VAD:** Silero provides ONNX examples in C++ and is MIT licensed. The model
  and ONNX Runtime can be added behind the VAD interface without a Python
  runtime. [Silero VAD](https://github.com/snakers4/silero-vad)
- **Audio capture:** miniaudio is a small cross-platform capture option with
  public-domain or MIT-0 terms; its single-header form can be isolated in one
  adapter source file. The vendored header is pinned to 0.11.26; its license
  is included beside it. [miniaudio license](https://github.com/mackron/miniaudio/blob/master/LICENSE)

Do not download models at runtime by default. Model acquisition should be an
explicit setup step with a documented source, checksum, and license. Model
weights have separate terms from inference libraries.

### Enable the native wake-word adapter (optional)

For Windows x64 with Visual Studio 2022, download the sherpa-onnx 2.0.3
shared-MD Release package and extract it locally. Then download the English
GigaSpeech KWS model archive to the local models folder. The sherpa-onnx code
is Apache-2.0; the KWS weights are a separate artifact, and their specific
redistribution/commercial terms are not clearly stated upstream. Keep the
weights local unless you verify those terms. [Windows binaries](https://k2-fsa.github.io/sherpa/onnx/install/windows/generated/download/windows_x64.html),
[English KWS model](https://k2-fsa.github.io/sherpa/onnx/kws/pretrained_models/index.html),
[model license discussion](https://github.com/k2-fsa/sherpa-onnx/issues/4235)

Generate the tokenized phrase file once during setup. This setup command uses
the sherpa-onnx CLI; the running Jarvis adapter itself remains native C++ and
does not start Python.

~~~powershell
python -m pip install sherpa-onnx
sherpa-onnx-cli text2token --tokens models/sherpa-onnx-kws-zipformer-gigaspeech-3.3M-2024-01-01/tokens.txt --tokens-type bpe --bpe-model models/sherpa-onnx-kws-zipformer-gigaspeech-3.3M-2024-01-01/bpe.model examples/hey_jarvis_keywords_raw.txt models/sherpa-onnx-kws-zipformer-gigaspeech-3.3M-2024-01-01/keywords.txt
cmake -S . -B build -DJARVIS_VOICE_ENABLE_SHERPA_KWS=ON -DJARVIS_VOICE_BUILD_WAKE_PROBE=ON -DSHERPA_ONNX_ROOT="C:/path/to/sherpa-onnx"
cmake --build build --config Release --target jarvis_wake_probe
./build/Release/jarvis_wake_probe.exe models/sherpa-onnx-kws-zipformer-gigaspeech-3.3M-2024-01-01 models/sherpa-onnx-kws-zipformer-gigaspeech-3.3M-2024-01-01/keywords.txt
~~~

Construct `SherpaKeywordDetector` with the extracted model directory,
generated keyword file, and its matching wake phrase, then pass it to
`VoiceInputManager`. The manager
applies `wake_threshold` and `sample_rate`; this KWS model requires 16 kHz
input and runs on CPU. Keep the sherpa shared runtime DLLs beside the final
Jarvis executable or on `PATH`. The optional `jarvis_wake_probe` listens for
up to 30 seconds and reports whether the phrase was detected; it does not
write captured audio to disk.

## Configuration reference

`VoiceConfig` supplies defaults and validates ranges. The host application
must map its own settings into this struct; this starter intentionally does
not invent a config-file parser.

| Field | Default | Purpose |
| --- | --- | --- |
| `enabled` | `false` | Voice subsystem opt-in |
| `wake_phrase` | `Hey Jarvis` | Wake keyword passed to detector adapter |
| `wake_threshold` | `0.25` | Wake decision threshold |
| `microphone_id` | empty | Adapter-selected default device |
| `sample_rate` | `16000` | Accepted rates: 16000, 32000, 48000 Hz |
| `language` | `auto` | Requested language or automatic detection |
| `vad_threshold` | `0.5` | Speech decision threshold |
| `silence_timeout_ms` | `900` | End-of-utterance silence (200–5000 ms) |
| `max_command_duration_ms` | `15000` | Utterance upper bound |
| `whisper_model` | `models/ggml-base.bin` | Model path for recognizer adapter |
| `inference_threads` | `4` | CPU thread hint for recognizer |
| `use_gpu` | `false` | Optional backend GPU hint |
| `offline_only` | `true` | Host policy: do not use network inference |
| `max_buffer_seconds` | `20` | Upper bound combined with command duration |

## Troubleshooting

- **No audio device:** have the capture adapter report a useful error through
  `on_error`; verify the OS microphone permission and selected device.
- **Selected microphone is not found:** `microphone_id` must exactly match the
  device name exposed by miniaudio. Leave it empty to use the OS default input.
- **Wake phrase is missed:** tune the threshold with recorded local test clips,
  verify the detector's expected sample rate/frame size, and test far-field
  audio. Avoid lowering the threshold without measuring false triggers.
- **First command syllable is missing:** keep the wake detector frame in the
  utterance pre-roll and test phrase-to-command transitions at several delays.
- **Silence never ends a turn:** check VAD frame duration and threshold, then
  adjust the silence timeout. The coordinator's VAD adapter must report speech
  frames consistently.
- **Transcription model is unavailable:** model paths are local and are not
  downloaded by this project. Verify the model file and backend compatibility.

## Development notes

The connected GitHub repository was empty during this initial setup. These
files are a local starter in the current workspace; this environment's GitHub
connection has read-only repository permission, so no remote commit or push was
made.
