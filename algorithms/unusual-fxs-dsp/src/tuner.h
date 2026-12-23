#pragma once
#include <stdint.h>

// 48 kHz input, 4:1 box decimator. Analysis is spread over 320
// decimated samples so each audio sample has bounded work.
struct Tuner {
    static constexpr unsigned N=2048, W=384, L=320;
    float ring[N], diff[L+1];
    unsigned pos, phase, filled, lag, anchor;
    float sum;
    uint32_t word;
    uint32_t pitch() const { return __atomic_load_n(&word,__ATOMIC_RELAXED); }
    void publish(uint32_t value) { __atomic_store_n(&word,value,__ATOMIC_RELAXED); }

    void reset() {
        for (unsigned i=0;i<N;++i) ring[i]=0;
        for (unsigned i=0;i<=L;++i) diff[i]=0;
        pos=phase=filled=lag=anchor=0; sum=0; publish(0);
    }
    float at(unsigned index) const { return ring[index & (N-1)]; }
    void analyze() {
        float normalized[L+1]; float cumulative=0;
        unsigned chosen=0;
        // Convert squared difference to cumulative mean normalized difference.
        for (unsigned t=1;t<=L;++t) {
            cumulative+=diff[t];
            normalized[t]=cumulative>1e-12f ? diff[t]*(float)t/cumulative : 1.0f;
        }
        for (unsigned t=8;t<L;++t) {
            if (normalized[t]<0.15f && normalized[t]<=normalized[t-1] && normalized[t]<normalized[t+1]) {
                chosen=t; break;
            }

        }
        if (!chosen) { publish(0); return; }
        float a=diff[chosen-1], b=diff[chosen], c=diff[chosen+1];
        float den=2*(a-2*b+c);
        float delta=den>1e-8f ? (a-c)/den : 0;
        // Correct parabolic interpolation for the curvature of a sinusoid.
        float w=6.283185307f/(float)chosen, h=w*0.5f, h2=h*h;
        float tangent=h*(1+h2*(1.0f/3+h2*(2.0f/15+h2*(17.0f/315))));
        float z=2*delta*tangent, z2=z*z;
        delta=z*(1+z2*(-1.0f/3+z2*(1.0f/5+z2*(-1.0f/7+z2/9))))/w;
        if (delta>0.5f) delta=0.5f;
        if (delta< -0.5f) delta=-0.5f;
        float period=(float)chosen+delta;
        float hz=12000.0f/period;
        if (hz<38.0f || hz>1400.0f) { publish(0); return; }
        publish((uint32_t)(hz*32.0f+0.5f));
    }
    void sample(float x) {
        if (!(x>=-8.0f && x<=8.0f)) x=0;
        sum+=x;
        if (++phase<4) return;
        phase=0;
        ring[pos]=sum*0.25f; sum=0;
        pos=(pos+1)&(N-1);
        if (filled<N) ++filled;
        if (filled<W+L) return;
        if (!lag) { anchor=pos; lag=1; }
        float d=0;
        for (unsigned i=0;i<W;++i) {
            float v=at(anchor-1-i)-at(anchor-1-i-lag);
            d+=v*v;
        }
        diff[lag]=d;
        if (++lag>L) { analyze(); lag=0; }
    }
};


