#define SUPERVISOR_FPS_SAMPLE_SECONDS 0.5
// Readings above this mean the timer is unreliable: restart it after two, and
// drop the performance counter after four.
#define SUPERVISOR_FPS_IMPLAUSIBLE_RATE 65.0f
enum
{
    SUPERVISOR_FPS_ANOMALIES_BEFORE_RESTART = 2,
    SUPERVISOR_FPS_ANOMALIES_BEFORE_FALLBACK = 4,
};
// Lag statistics count nearly full speed as full speed.
#define SUPERVISOR_LAG_TARGET_FPS 60.0
#define SUPERVISOR_LAG_FULL_SPEED_FPS 57.0f

// Shared FPS sampler, included inside th095 by Main.cpp and the portable test.
// The sample timestamp and anomaly count are independent Main-owned globals,
// not members beyond the constructor-proven Supervisor boundary.
void Supervisor::CalculateFps()
{
    f64 duration;
    f64 currentTime;

    currentTime = g_GameWindow.GetTimestamp();
    if (g_LastFpsTimestamp > currentTime)
    {
        g_LastFpsTimestamp = currentTime;
    }

    if (currentTime - g_LastFpsTimestamp >= SUPERVISOR_FPS_SAMPLE_SECONDS)
    {
        duration = currentTime - g_LastFpsTimestamp;
        g_LastFpsTimestamp += duration;
        this->currentFps =
            static_cast<f64>(this->fpsFrameCount) / duration;

        if (this->currentFps > SUPERVISOR_FPS_IMPLAUSIBLE_RATE)
        {
            g_FpsClockAnomalyCount++;
            if (g_FpsClockAnomalyCount == SUPERVISOR_FPS_ANOMALIES_BEFORE_RESTART)
            {
                g_GameWindow.lastTimestamp =
                    g_GameWindow.currentTimestamp =
                        g_GameWindow.lastFrameTime =
                            g_GameWindow.timeOrigin =
                                g_GameWindow.GetTimestamp();
            }
            else if (g_FpsClockAnomalyCount == SUPERVISOR_FPS_ANOMALIES_BEFORE_FALLBACK)
            {
                g_GameWindow.performanceFrequency.QuadPart = 0;
                g_GameWindow.lastTimestamp =
                    g_GameWindow.currentTimestamp =
                        g_GameWindow.lastFrameTime =
                            g_GameWindow.timeOrigin =
                                g_GameWindow.GetTimestamp();
                g_FpsClockAnomalyCount = 0;
            }
        }
        else
        {
            g_FpsClockAnomalyCount = 0;
        }

        if (g_ActivePhotoGameTask != NULL &&
            g_ActivePhotoGameTask->resultScreenActive == 0 &&
            g_ActivePhotoGameTask->captureActive == 0 &&
            g_ActivePhotoGameTask->gameplayLoadActive == 0 &&
            g_ActivePhotoGameTask->playerDeathTransitionComplete == 0 &&
            g_ActivePhotoGameTask->photoLimitTransitionComplete == 0 &&
            g_ActivePhotoGameTask->resetFpsSample == 0)
        {
            this->lagDenominator += SUPERVISOR_LAG_TARGET_FPS;
            if (this->currentFps > SUPERVISOR_LAG_FULL_SPEED_FPS)
            {
                this->lagNumerator += SUPERVISOR_LAG_TARGET_FPS;
            }
            else
            {
                this->lagNumerator += this->currentFps;
            }
        }

        if (g_ActivePhotoGameTask != NULL)
        {
            g_ActivePhotoGameTask->resetFpsSample = 0;
        }
        this->fpsFrameCount = 0;
    }
}
