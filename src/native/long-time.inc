// Scope: the empty standalone TDM instance. Only the cached seconds
// returned by the mode on the local branch, never the two session timestamps.
namespace countdown {
struct Test {
    bool active{},done{},byScore{};
    double elapsed{},span{};
    uintptr_t hud{};
    float last{};
    unsigned frames{};
} static timer;
static bool eligible(uintptr_t m){
    return trial.armed && isolated(m,table()) && readable(m,0x1800) &&
        object(trial.world+0xf0)==m && bridge::owns(trial.a) &&
        bridge::pool.liveMode==m && trial.ticks<limitFrames &&
        GetTickCount64()-trial.started<limitMs;
}
static void finish(uintptr_t m,bool expired){
    if(!timer.active)return;
    path::impact::receiver::syncAudio(false);
    timer.active=false;
    timer.done=true;timer.last=0.0f;
    const bool cleared=m==trial.mode;
    mark(expired?"CLOCK_ZERO":"CLOCK_STOP",cleared?1u:0u);
}
static void begin(FILE* f,uintptr_t m,uintptr_t ms){
    if(ms!=3000 || timer.active || timer.done || !eligible(m))return;
    timer.hud=object(m+0x4b8);
    timer.span=roundSeconds;
    timer.last=static_cast<float>(timer.span);
    timer.active=true;
    fprintf(f,"CLOCK_BEGIN\t%llu\t%.2f\t%u\n",ms,timer.span,trial.ticks);
}
static void advance(uintptr_t m,float delta){
    if(!timer.active)return;
    if(!eligible(m) || !(delta>=0 && delta<1.0f)){
        finish(m,false);
        return;
    }
    ++timer.frames;
    timer.elapsed+=delta;
    if(timer.elapsed>=timer.span){finish(m,true);return;}
    timer.last=static_cast<float>(timer.span-timer.elapsed);
}
static void sample(FILE* f,uintptr_t m,uintptr_t ms){
    if(!readable(m,0x1800) || !trial.armed || m!=trial.mode)return;
    const auto seconds=*reinterpret_cast<const float*>(m+0x17f0);
    fprintf(f,"SECONDS\t%llu\t%u\t%u\t%.6f\t%.6f\t%u\t%u\n",ms,timer.active?1u:0u,timer.frames,
        timer.elapsed,static_cast<double>(seconds),trial.ticks,timer.done?1u:0u);
}
}
