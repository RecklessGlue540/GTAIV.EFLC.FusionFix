module;

#include <common.hxx>

export module cutscenes;

import common;
import comvars;

namespace CCutsceneManager
{
    static inline int dword_14C57B8;

    static inline float dword_14C5798;
    static inline float dword_14C579C;
    static inline float dword_14C57A0;
    static inline float dword_14C57A4;
    static inline float dword_14C57A8;
    static inline float dword_14C57AC;
    static inline float dword_14C57B0;
    static inline float dword_14C57B4;

    static inline float dword_14C57BC;
    static inline float dword_14C57C0;
    static inline float dword_14C57C4;
    static inline float dword_14C57C8;
    static inline float dword_14C57CC;
    static inline float dword_14C57D0;
    static inline float dword_14C57D4;
    static inline float dword_14C57D8;

    SafetyHookInline shGetTimeStep = {};
    void __cdecl GetTimeStep(float* pTimeStepMs)
    {
        float previousTimeStepMs = *pTimeStepMs;
        float audioOffsetMs = 0.0f;
        int audioPlayTimeMs = audCutsceneAudioEntity::GetPlayTimeMs(g_CutsceneAudioEntity);

        if (CGameLogic::ms_CurrentEpisodeIndex == 2)
        {
            int initFlags = dword_14C57B8;

            if ((initFlags & 1) == 0)
            {
                initFlags |= 1;
                dword_14C57B8 = initFlags;
                dword_14C5798 = 120.0f;
                dword_14C579C = 0.0f;
                dword_14C57A4 = 180.0f;
                dword_14C57A8 = -300.0f;
                dword_14C57B0 = 350.0f;
                dword_14C57B4 = -500.0f;
                dword_14C57A0 = 0.016666668f;
                dword_14C57AC = 0.005882353f;
            }

            if ((initFlags & 2) == 0)
            {
                dword_14C57B8 = initFlags | 2;
                dword_14C57BC = 45.0f;
                dword_14C57C0 = 0.0f;
                dword_14C57C8 = 180.0f;
                dword_14C57CC = -400.0f;
                dword_14C57D4 = 350.0f;
                dword_14C57D8 = -400.0f;
                dword_14C57C4 = 0.0074074073f;
                dword_14C57D0 = 0.005882353f;
            }

            if (_stricmp(CCutsceneManager::ms_cName, "e2_int") == 0)
            {
                float cutsceneTimeSeconds = audioPlayTimeMs * 0.001f;

                if (cutsceneTimeSeconds - dword_14C5798 < 0.0f)
                    audioOffsetMs = dword_14C579C;
                else
                    audioOffsetMs = (cutsceneTimeSeconds - dword_14C5798) * dword_14C57A0 * (dword_14C57A8 - dword_14C579C) + dword_14C579C;

                if (cutsceneTimeSeconds - dword_14C57A4 >= 0.0f)
                    audioOffsetMs = (cutsceneTimeSeconds - dword_14C57A4) * dword_14C57AC * (dword_14C57B4 - dword_14C57A8) + dword_14C57A8;

                if (cutsceneTimeSeconds - dword_14C57B0 >= 0.0f)
                    audioOffsetMs = dword_14C57B4;
            }
            else if (_stricmp(CCutsceneManager::ms_cName, "GT06_AA") == 0)
            {
                float cutsceneTimeSeconds = audioPlayTimeMs * 0.001f;

                if (cutsceneTimeSeconds - dword_14C57BC < 0.0f)
                    audioOffsetMs = dword_14C57C0;
                else
                    audioOffsetMs = (cutsceneTimeSeconds - dword_14C57BC) * dword_14C57C4 * (dword_14C57CC - dword_14C57C0) + dword_14C57C0;

                if (cutsceneTimeSeconds - dword_14C57C8 >= 0.0f)
                    audioOffsetMs = (cutsceneTimeSeconds - dword_14C57C8) * dword_14C57D0 * (dword_14C57D8 - dword_14C57CC) + dword_14C57CC;

                if (cutsceneTimeSeconds - dword_14C57D4 >= 0.0f)
                    audioOffsetMs = dword_14C57D8;
            }
            else
            {
                audioOffsetMs = 0.0f;
            }
        }

        int adjustedAudioTimeMs;

        if (audioPlayTimeMs == -1)
        {
            adjustedAudioTimeMs = -1;
        }
        else
        {
            adjustedAudioTimeMs = audioPlayTimeMs + static_cast<int>(audioOffsetMs);

            if (adjustedAudioTimeMs < 0)
                adjustedAudioTimeMs = 0;
        }

        static bool clockLocked = false;
        static double smoothClockMs = 0.0;

        float newTimeStepMs;

        // State 8 represents the normal playback of a cutscene.
        // When the cutscene is switching sections or the screen is fading the game's own timestep is used instead, which is why cutscenes are smooth during those moments in the vanilla game.
        if (CCutsceneManager::ms_State != 8)
        {
            clockLocked = false;
            newTimeStepMs = CTimer::GetTimeStep() * 1000.0f + previousTimeStepMs;
        }
        // When no audio is available, the system timestep is used. This check is likely hit when the cutscenes.rpf archive is missing, and would be the reason why cutscenes suddenly become smooth because of it in the vanilla game.
        else if (adjustedAudioTimeMs == -1)
        {
            clockLocked = false;
            newTimeStepMs = CTimer::GetSystemTimeStep() * 1000.0f + previousTimeStepMs;
        }
        // When the cutscene state is 8, i.e. normal playback, the audio timestep is used, which is a bit flawed in the vanilla game as the timestep is taken straight from the position of the audio which doesn't advance evenly with the rendered frames.
        // It updates in steps, so some frames don't move at all while later ones jump to catch up, making animations stuttery regardless of frame rate.
        // Here we keep track of our own clock instead: it advances by the frame time for smooth motion, and is gently pulled toward the audio position so things stay in sync.
        else
        {
            if (!clockLocked || std::abs(adjustedAudioTimeMs - smoothClockMs) > 250.0)
            {
                clockLocked = true;
                smoothClockMs = adjustedAudioTimeMs;
            }
            else
            {
                double frameDeltaMs = CTimer::GetSystemTimeStep() * 1000.0;

                // Advance smoothly by the frame time
                double clockMs = smoothClockMs + frameDeltaMs;

                // Pull gently toward the audio to cancel drift
                clockMs += (adjustedAudioTimeMs - clockMs) * std::min(1.0, frameDeltaMs / 500.0);

                // Never step more than 50 ms ahead
                if (clockMs > adjustedAudioTimeMs + 50.0)
                    clockMs = adjustedAudioTimeMs + 50.0;

                // Never step backwards
                if (smoothClockMs < clockMs)
                    smoothClockMs = clockMs;
            }

            // Make the smoothened clock relative to the last audio start to get the cutscene time, just like the adjusted audio in the vanilla function
            newTimeStepMs = static_cast<float>(smoothClockMs - CCutsceneManager::ms_fTimePassedSinceLastAudioStart);

            if (newTimeStepMs < 0.0f)
                newTimeStepMs = 0.0f;
        }

        *pTimeStepMs = newTimeStepMs;
    }

    // Original function, for reference
    /*void __cdecl GetTimeStep(float* a1)
    {
        float v0 = *a1;
        float v1 = 0.0f;
        int PlayTimeMs = audCutsceneAudioEntity::GetPlayTimeMs(g_CutsceneAudioEntity);

        if (CGameLogic::ms_CurrentEpisodeIndex == 2)
        {
            int v3 = dword_14C57B8;

            if ((v3 & 1) == 0)
            {
                v3 |= 1;
                dword_14C57B8 = v3;
                dword_14C5798 = 120.0f;
                dword_14C579C = 0.0f;
                dword_14C57A4 = 180.0f;
                dword_14C57A8 = -300.0f;
                dword_14C57B0 = 350.0f;
                dword_14C57B4 = -500.0f;
                dword_14C57A0 = 0.016666668f;
                dword_14C57AC = 0.005882353f;
            }

            if ((v3 & 2) == 0)
            {
                dword_14C57B8 = v3 | 2;
                dword_14C57BC = 45.0f;
                dword_14C57C0 = 0.0f;
                dword_14C57C8 = 180.0f;
                dword_14C57CC = -400.0f;
                dword_14C57D4 = 350.0f;
                dword_14C57D8 = -400.0f;
                dword_14C57C4 = 0.0074074073f;
                dword_14C57D0 = 0.005882353f;
            }

            if (_stricmp(CCutsceneManager::ms_cName, "e2_int") == 0)
            {
                float v4 = PlayTimeMs * 0.001f;

                if (v4 - dword_14C5798 < 0.0f)
                    v1 = dword_14C579C;
                else
                    v1 = (v4 - dword_14C5798) * dword_14C57A0 * (dword_14C57A8 - dword_14C579C) + dword_14C579C;

                if (v4 - dword_14C57A4 >= 0.0f)
                    v1 = (v4 - dword_14C57A4) * dword_14C57AC * (dword_14C57B4 - dword_14C57A8) + dword_14C57A8;

                if (v4 - dword_14C57B0 >= 0.0f)
                    v1 = dword_14C57B4;
            }
            else if (_stricmp(CCutsceneManager::ms_cName, "GT06_AA") == 0)
            {
                float v5 = PlayTimeMs * 0.001f;

                if (v5 - dword_14C57BC < 0.0f)
                    v1 = dword_14C57C0;
                else
                    v1 = (v5 - dword_14C57BC) * dword_14C57C4 * (dword_14C57CC - dword_14C57C0) + dword_14C57C0;

                if (v5 - dword_14C57C8 >= 0.0f)
                    v1 = (v5 - dword_14C57C8) * dword_14C57D0 * (dword_14C57D8 - dword_14C57CC) + dword_14C57CC;

                if (v5 - dword_14C57D4 >= 0.0f)
                    v1 = dword_14C57D8;
            }
            else
            {
                v1 = 0.0f;
            }
        }

        int v6;

        if (PlayTimeMs == -1)
        {
            v6 = -1;
        }
        else
        {
            v6 = PlayTimeMs + static_cast<int>(v1);

            if (v6 < 0)
                v6 = 0;
        }

        float v7;

        if (CCutsceneManager::ms_State != 8)
        {
            v7 = CTimer::GetTimeStep() * 1000.0f + v0;
        }
        else if (v6 == -1)
        {
            v7 = CTimer::GetSystemTimeStep() * 1000.0f + v0;
        }
        else
        {
            v7 = v6 - CCutsceneManager::ms_fTimePassedSinceLastAudioStart;

            if (v7 < 0.0f)
                v7 = 0.0f;
        }

        *a1 = v7;
    }*/
}

class Cutscenes
{
public:
    Cutscenes()
    {
        FusionFix::onInitEventAsync() += []()
        {
            // Fix "flickery" jump cuts and random FOV behavior at high frame rates in cutscenes
            // This is caused by two additional checks added by the PC devs into a conditional in cutscene jump cut code, which don't exist on console.
            auto pattern = find_pattern("83 3D ? ? ? ? ? 0F 8E ? ? ? ? 83 FF ? 0F 94 C1", "83 3D ? ? ? ? ? 0F 8E ? ? ? ? 83 F8 ? 0F 94 C0");
            injector::MakeNOP(pattern.get_first(0), 27, true);

            // Cutscene jitter workarounds
            // Very hacky, seems quite tricky to find the real source of the jitter and just patch that.
            // The main guess is that the jitter seems to be caused by some PostFX stuff (Mostly DOF?), and only at frame rates higher than 30.
            // Xbox lacks all of this nonsense somehow, it also seems like the above patch seems to somewhat mitigate the problem but cutscenes like lilj2_a still clearly exhibit the problem.
            {
                // By Sergeanur
                pattern = find_pattern("E8 ? ? ? ? 8B 4C 24 2C 5F 5E 33 CC B0 01", "E8 ? ? ? ? 8B 4C 24 2C 5F 5E 5B");

                static void* patchOffset = pattern.get_first(0);

                static void* pUpdateCameraFromPhase = injector::GetBranchDestination(patchOffset).get<void*>();

                pattern = find_pattern("C6 44 24 ? ? A1 ? ? ? ? 83 FF 03", "C6 44 24 ? ? 83 F9 03");
                static void* pJumpCutFlagByte = pattern.get_first(4);
                static double incrementalTimeStep = 0.0;

                struct CCamAnimated
                {
                    uint8_t pad0[0x20];
                    rage::Vector3 m_matrixB;
                    uint8_t pad1[0x14];
                    rage::Vector3 m_matrixPos;
                    uint8_t pad2[0x4B4];

                    bool UpdateCameraFromPhase(float fPhase)
                    {
                        return ((bool(__thiscall*)(CCamAnimated*, float))pUpdateCameraFromPhase)(this, fPhase);
                    }

                    bool UpdateCameraFromPhaseHook(float fPhase)
                    {
#if 1
                        incrementalTimeStep += CTimer::GetTimeStep();

                        CCamAnimated temp = *this;

                        injector::WriteMemory<uint8_t>(pJumpCutFlagByte, 1, true);
                        bool result = UpdateCameraFromPhase(fPhase) != 0.0;

                        CCamAnimated temp2 = *this;

                        if (incrementalTimeStep < 0.3333)
                            return result;

                        *this = temp;

                        injector::WriteMemory<uint8_t>(pJumpCutFlagByte, 0, true);
                        bool result2 = UpdateCameraFromPhase(fPhase) != 0.0;

                        temp = *this;

                        if (fabs(temp.m_matrixB.x - temp2.m_matrixB.x) > 0.03333f
                            || fabs(temp.m_matrixB.y - temp2.m_matrixB.y) > 0.03333f
                            || fabs(temp.m_matrixB.z - temp2.m_matrixB.z) > 0.03333f
                            || fabs(temp.m_matrixPos.x - temp2.m_matrixPos.x) > 0.3333f
                            || fabs(temp.m_matrixPos.y - temp2.m_matrixPos.y) > 0.3333f
                            || fabs(temp.m_matrixPos.z - temp2.m_matrixPos.z) > 0.3333f)
                        {
                            incrementalTimeStep = 0.0;
                            *this = temp2;
                            return result;
                        }
                        return result2;
#else
                        return UpdateCameraFromPhase(fPhase) != 0.0;
#endif
                    }
                };

                auto dest = &CCamAnimated::UpdateCameraFromPhaseHook;
                injector::MakeCALL(patchOffset, *(void**)&dest, true);

                pattern = find_pattern("E8 ? ? ? ? 8B CD 88 44 24 0F", "E8 ? ? ? ? 8B CF 88 44 24 0F");
                injector::MakeCALL(pattern.get_first(0), *(void**)&dest, true);

                // ??? kinda affects anims idk ???
                pattern = find_pattern("F3 0F 11 86 ? ? ? ? 5E 5B 8B 4C 24 30 33 CC E8 ? ? ? ? 83 C4 34 C2 04 00", "F3 0F 11 8F ? ? ? ? 5F 5E B8 ? ? ? ? 5D 83 C4 2C C2 04 00");
                if (!pattern.empty())
                    injector::MakeNOP(pattern.get_first(0), 8, true);

                pattern = find_pattern("F3 0F 11 86 ? ? ? ? 5F 5E B8 ? ? ? ? 5B 8B 4C 24 30 33 CC E8 ? ? ? ? 83 C4 34 C2 04 00", "F3 0F 11 8F ? ? ? ? C6 87 ? ? ? ? ? 5F 5E B8 ? ? ? ? 5D 83 C4 2C C2 04 00");
                if (!pattern.empty())
                    injector::MakeNOP(pattern.get_first(0), 8, true);
            }

            // Fix cutscene animation stuttering caused by cutscene audio processing overhead
            // Interestingly enough, this is not a problem at all on PS3, is less of a problem on Xbox 360, but on PC its very jarring.
            {
                pattern = find_pattern("51 56 8B 74 24 ? 57 F3 0F 10 06", "51 56 57 8B 7C 24 ? F3 0F 10 07");
                CCutsceneManager::shGetTimeStep = safetyhook::create_inline(pattern.get_first(0), CCutsceneManager::GetTimeStep);
            }
        };
    }
} Cutscenes;