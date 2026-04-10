# Mathematical Foundations of Signal-Aware Granular Texture Synthesis

**Author:** Mehdi Bourezza  
**Level:** Master 2 — Applied Mathematics (ENSIMAG MMIS equivalent)  
**Date:** April 2026

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Discrete-Time Signal Representation](#2-discrete-time-signal-representation)
3. [Short-Time Fourier Transform and Spectral Analysis](#3-short-time-fourier-transform-and-spectral-analysis)
4. [Spectral Feature Extraction](#4-spectral-feature-extraction)
5. [Granular Synthesis: Mathematical Model](#5-granular-synthesis-mathematical-model)
6. [Control Signal Mapping and Smoothing](#6-control-signal-mapping-and-smoothing)
7. [Effects: Wavefolder and Feedback Delay](#7-effects-wavefolder-and-feedback-delay)
8. [Stereo Panning Model](#8-stereo-panning-model)
9. [System Stability and Convergence Analysis](#9-system-stability-and-convergence-analysis)
10. [Computational Complexity](#10-computational-complexity)
11. [References](#11-references)

---

## 1. Introduction

This document presents the mathematical foundations of a real-time granular texture synthesis system driven by spectral analysis of an incoming audio signal. The system belongs to the class of **adaptive audio effects**: processors whose behavior is modulated by features extracted from the input signal itself, creating a feedback loop between analysis and synthesis.

The central idea is to extract a set of continuous **control signals** from the input audio — measuring its spectral density, spectral flux, and amplitude envelope — and use these to parametrize a granular synthesis engine in real time. The mapping between analysis and synthesis is designed to produce **complementary** textures: when the input is spectrally sparse, the engine generates denser textures, and vice versa.

We formalize each component of the system using the language of discrete-time signal processing, functional analysis, and linear systems theory. The treatment assumes familiarity with Fourier analysis, linear algebra, and basic probability, consistent with a Master 2 applied mathematics curriculum.

---

## 2. Discrete-Time Signal Representation

### 2.1 Signal Model

Let the input audio signal be a discrete-time sequence:

$$x[n] \in \mathbb{R}, \quad n \in \mathbb{Z}$$

sampled at rate $f_s$ (typically $f_s = 44100$ Hz). For a stereo signal with channels $x_L[n]$ and $x_R[n]$, we define the mono analysis signal as:

$$x_{\text{mono}}[n] = \frac{1}{2}(x_L[n] + x_R[n])$$

All spectral analysis operates on $x_{\text{mono}}[n]$. Stereo information is preserved in the synthesis path.

### 2.2 Circular Buffer (Ring Buffer)

The granular engine requires random access to recent audio history. We define a circular buffer $\mathcal{B}$ of length $L = 2f_s$ (2 seconds of audio):

$$\mathcal{B}[k] = x[n - k], \quad k \in \{0, 1, \ldots, L-1\}$$

The write operation at time $n$ is:

$$\mathcal{B}[n \bmod L] \leftarrow x[n]$$

Reading at fractional position $p \in \mathbb{R}$ uses linear interpolation (see Section 5.4).

---

## 3. Short-Time Fourier Transform and Spectral Analysis

### 3.1 The STFT Framework

Global Fourier analysis is not suitable for time-varying signals — it provides frequency content but loses temporal localization. The Short-Time Fourier Transform (STFT) resolves this by applying the Discrete Fourier Transform (DFT) to successive windowed segments of the signal.

Given a window function $w[n]$ of length $N$ and a frame at time index $m$, the windowed segment is:

$$x_m[n] = x[n + mH] \cdot w[n], \quad n \in \{0, 1, \ldots, N-1\}$$

where $H$ is the **hop size** (the number of samples between successive frames). In our implementation, $N = 1024$ and $H = N$ (no overlap, see Section 9.2 for justification).

The DFT of the windowed frame is:

$$X_m[k] = \sum_{n=0}^{N-1} x_m[n] \cdot e^{-j2\pi kn/N}, \quad k \in \{0, 1, \ldots, N-1\}$$

where $j = \sqrt{-1}$ is the imaginary unit. This is computed via the **Fast Fourier Transform** (FFT), which evaluates the DFT in $\mathcal{O}(N \log N)$ operations instead of $\mathcal{O}(N^2)$.

### 3.2 Magnitude Spectrum

The magnitude spectrum captures the amplitude of each frequency component, discarding phase information (which is not needed for our feature extraction):

$$|X_m[k]| = \sqrt{\text{Re}(X_m[k])^2 + \text{Im}(X_m[k])^2}$$

Due to the symmetry of real-valued DFTs ($|X_m[k]| = |X_m[N-k]|$), we only retain the first $K = N/2 + 1 = 513$ bins. Each bin $k$ corresponds to a physical frequency:

$$f_k = k \cdot \frac{f_s}{N}$$

At $f_s = 44100$ Hz and $N = 1024$, the frequency resolution is $\Delta f = f_s / N \approx 43.07$ Hz.

### 3.3 Window Function: The Hann Window

The choice of window function controls the trade-off between **frequency resolution** (ability to distinguish two close frequencies) and **spectral leakage** (false energy spread to adjacent bins caused by the finite frame length).

We use the **Hann window** (also called Hanning), defined as:

$$w[n] = \frac{1}{2}\left(1 - \cos\left(\frac{2\pi n}{N-1}\right)\right), \quad n \in \{0, 1, \ldots, N-1\}$$

**Properties of the Hann window:**
- Belongs to the family of raised cosine windows
- Smoothly tapers to zero at both endpoints: $w[0] = w[N-1] = 0$
- This eliminates discontinuities at frame boundaries, which would cause spectral leakage
- Main lobe width: $4\Delta f$ (twice that of a rectangular window)
- First sidelobe attenuation: $-31.5$ dB (significantly better than rectangular's $-13.3$ dB)

The Hann window can be expressed as a sum of complex exponentials:

$$w[n] = \frac{1}{2} - \frac{1}{2}\cos\left(\frac{2\pi n}{N-1}\right) = \frac{1}{2}\delta[0] - \frac{1}{4}\delta[-1] - \frac{1}{4}\delta[+1]$$

in the frequency domain, meaning its DFT is a weighted sum of three shifted sinc functions. This is what causes the wider main lobe but suppressed sidelobes.

---

## 4. Spectral Feature Extraction

From each magnitude spectrum $|X_m[k]|$, we extract three continuous-valued features.

### 4.1 Spectral Density

**Definition:** The ratio of energy concentrated in the mid-high frequency range to total energy.

Let $k_{\text{low}} = \lfloor 500 / \Delta f \rfloor$ and $k_{\text{high}} = \lfloor 8000 / \Delta f \rfloor$ define the mid-high band boundaries. The spectral density at frame $m$ is:

$$\rho_m = \frac{\sum_{k=k_{\text{low}}}^{k_{\text{high}}} |X_m[k]|^2}{\sum_{k=0}^{K-1} |X_m[k]|^2}$$

By **Parseval's theorem**, the sum of squared magnitudes is proportional to the signal's energy in the time domain:

$$\sum_{k=0}^{N-1} |X_m[k]|^2 = N \sum_{n=0}^{N-1} |x_m[n]|^2$$

Therefore $\rho_m$ represents the **fraction of signal energy in the 500–8000 Hz band**.

**Domain:** $\rho_m \in [0, 1]$. A pure sine wave at 200 Hz gives $\rho_m \approx 0$. White noise gives $\rho_m \approx (8000 - 500) / (f_s/2) \approx 0.34$.

**Singularity handling:** When the input is silent, the denominator approaches zero. We define:

$$\rho_m = \begin{cases} \frac{\sum_{k_{\text{low}}}^{k_{\text{high}}} |X_m[k]|^2}{\sum_{k=0}^{K-1} |X_m[k]|^2} & \text{if } \sum_{k} |X_m[k]|^2 > \epsilon \\ 0 & \text{otherwise} \end{cases}$$

where $\epsilon = 10^{-10}$ is a numerical guard threshold.

### 4.2 Spectral Flux

**Definition:** A measure of how rapidly the spectral content is changing between successive frames. Spectral flux is a standard feature in Music Information Retrieval (MIR) for onset detection (see Dixon, 2006).

The **half-rectified spectral flux** at frame $m$ is:

$$\phi_m = \sum_{k=0}^{K-1} H\big(|X_m[k]| - |X_{m-1}[k]|\big)$$

where $H(\cdot)$ is the half-wave rectifier:

$$H(x) = \max(0, x) = \frac{x + |x|}{2}$$

**Why half-rectified?** We only count *increases* in spectral energy, not decreases. This makes the feature sensitive to **onsets** (new energy appearing, like a drum hit) but insensitive to energy decay (which is not a musically significant event for our purpose).

**Normalization:** The raw flux depends on the number of bins and the overall signal level. We normalize to $[0, 1]$:

$$\hat{\phi}_m = \min\left(\frac{\phi_m}{K \cdot \alpha_{\text{flux}}}, 1\right)$$

where $\alpha_{\text{flux}} = 0.01$ is an empirical scaling factor calibrated so that typical audio material produces values distributed across the usable range.

### 4.3 RMS Envelope

**Definition:** The Root Mean Square (RMS) value measures the signal's power (perceived loudness).

For a block of $B$ samples starting at time $n$:

$$\text{RMS}[n] = \sqrt{\frac{1}{B}\sum_{i=0}^{B-1} x[n+i]^2}$$

In practice, we use a **ballistic envelope follower** rather than a block-based RMS. This is a first-order IIR (Infinite Impulse Response) filter applied to the absolute value of the signal:

$$y[n] = \begin{cases} \alpha_a \cdot |x[n]| + (1 - \alpha_a) \cdot y[n-1] & \text{if } |x[n]| > y[n-1] \quad \text{(attack)} \\ \alpha_r \cdot |x[n]| + (1 - \alpha_r) \cdot y[n-1] & \text{if } |x[n]| \leq y[n-1] \quad \text{(release)} \end{cases}$$

where the smoothing coefficients are derived from time constants:

$$\alpha_a = 1 - e^{-1/(f_s \cdot \tau_a)}, \quad \alpha_r = 1 - e^{-1/(f_s \cdot \tau_r)}$$

with $\tau_a = 5$ ms (fast attack — catches transient onsets) and $\tau_r = 200$ ms (slow release — maintains level between beats).

**Mathematical interpretation:** This is a piecewise-linear first-order system with different time constants for increasing and decreasing inputs. The output $y[n]$ is a smooth, asymmetric envelope of the signal's amplitude.

### 4.4 Spectral Centroid

**Definition:** The spectral centroid is the first moment (center of mass) of the magnitude spectrum, interpreted as a probability distribution over frequency.

$$c_m = \frac{\sum_{k=1}^{K-1} f_k \cdot |X_m[k]|}{\sum_{k=1}^{K-1} |X_m[k]|}$$

where $f_k = k \cdot f_s / N$ is the frequency of bin $k$. We skip $k=0$ (the DC component, which has no meaningful frequency).

**Units:** The centroid $c_m$ has units of Hertz and represents the "brightness" of the sound. A bass-heavy signal might have $c_m \approx 300$ Hz; a bright cymbal might have $c_m \approx 5000$ Hz.

**Conversion to pitch offset:** We convert the centroid to a musical pitch deviation in semitones relative to a reference frequency $f_{\text{ref}} = 1000$ Hz:

$$\Delta_{\text{semi}} = 12 \cdot \log_2\left(\frac{c_m}{f_{\text{ref}}}\right)$$

This uses the standard equal temperament relation where one octave = 12 semitones = frequency doubling. The offset is clamped to $[-12, +12]$ semitones and scaled by a factor of $0.3$ to keep the influence subtle.

---

## 5. Granular Synthesis: Mathematical Model

### 5.1 Theoretical Framework

Granular synthesis, formalized by Gabor (1947) and extended by Roads (2001), represents sound as a superposition of short sound fragments called **grains**. Each grain is a time-localized, windowed segment of audio.

The output of the granular engine at sample $n$ is:

$$y[n] = \sum_{i=1}^{G} g_i[n]$$

where $G$ is the number of active grains and $g_i[n]$ is the contribution of grain $i$ at time $n$.

### 5.2 Single Grain Model

A grain $i$ is defined by a parameter tuple:

$$\theta_i = (s_i, \ell_i, r_i, p_i, a_i)$$

where:
- $s_i \in \{0, \ldots, L-1\}$: start position in the ring buffer
- $\ell_i \in \mathbb{N}^+$: grain length in samples
- $r_i \in \mathbb{R}^+$: pitch ratio (playback speed, $r_i = 1$ means original pitch)
- $p_i \in [-1, 1]$: stereo pan position
- $a_i \in [0, 1]$: amplitude

The grain's audio output at its internal time $t$ (where $t$ goes from $0$ to $\ell_i - 1$) is:

$$g_i[t] = a_i \cdot w_H\left(\frac{t}{\ell_i}\right) \cdot \mathcal{B}_{\text{interp}}(s_i + r_i \cdot t)$$

where:
- $w_H(\cdot)$ is the Hann envelope (Section 5.3)
- $\mathcal{B}_{\text{interp}}(\cdot)$ is the ring buffer read with interpolation (Section 5.4)

The grain is **active** for $t \in [0, \ell_i / r_i)$ — note that pitch-shifting changes the effective duration.

### 5.3 Grain Envelope

Each grain is multiplied by a Hann window to ensure smooth onset and offset (preventing clicks):

$$w_H(\tau) = \frac{1}{2}\left(1 - \cos(2\pi\tau)\right), \quad \tau \in [0, 1]$$

where $\tau = t / \ell_i$ is the normalized grain position.

**Properties:**
- $w_H(0) = w_H(1) = 0$: zero at boundaries (no clicks)
- $w_H(0.5) = 1$: maximum at grain center
- Continuous first derivative at boundaries (smooth crossfades between overlapping grains)

### 5.4 Pitch Shifting via Resampling

Pitch shifting is achieved by reading the ring buffer at a rate different from unity. For a pitch ratio $r_i$, the read position advances by $r_i$ samples per output sample:

$$p_{\text{read}}(t) = s_i + r_i \cdot t$$

Since $r_i \cdot t$ is generally not an integer, we need to **interpolate** between adjacent samples. We use **linear interpolation**:

$$\mathcal{B}_{\text{interp}}(p) = (1 - \alpha) \cdot \mathcal{B}[\lfloor p \rfloor \bmod L] + \alpha \cdot \mathcal{B}[(\lfloor p \rfloor + 1) \bmod L]$$

where $\alpha = p - \lfloor p \rfloor$ is the fractional part.

**The pitch-frequency relationship** follows the equal temperament scale. A shift of $\delta$ semitones corresponds to:

$$r = 2^{\delta/12}$$

For example: $+12$ semitones (one octave up) gives $r = 2$, meaning we read through the buffer twice as fast, halving all wavelengths and doubling all frequencies.

**Aliasing consideration:** When $r > 1$ (pitch up), the effective Nyquist frequency of the grain decreases to $f_s / (2r)$. For our maximum shift of $\pm 6$ semitones ($r \in [0.707, 1.414]$), the Nyquist remains above 15.6 kHz, which is acceptable for a texture layer.

### 5.5 Grain Scheduling

The grain scheduler triggers new grains at intervals determined by the control signals. Let $\lambda$ be the instantaneous grain rate (grains per second). The inter-grain interval in samples is:

$$I = \left\lfloor \frac{f_s}{\lambda} \cdot J \right\rfloor$$

where $J \sim \mathcal{U}(0.8, 1.2)$ is a uniform random jitter factor that prevents mechanical regularity. The jitter ensures that even at a constant grain rate, the grain onsets are slightly randomized, producing a more natural texture.

The grain rate $\lambda$ is computed from the control signals (see Section 6).

### 5.6 Grain Pool

The engine maintains a fixed pool of $G_{\max} = 32$ grain slots. When the scheduler triggers a new grain:

1. Find the first inactive slot ($g_i.\text{active} = \text{false}$)
2. If all slots are active, skip (no grain spawned)
3. Otherwise, initialize the grain with parameters derived from the current CV state

This fixed-pool approach avoids dynamic memory allocation on the audio thread, which is essential for real-time performance (see Section 10).

---

## 6. Control Signal Mapping and Smoothing

### 6.1 The Mapping Function

The core intelligence of the system is the **mapping** from analysis features to grain parameters. Let the analysis state at time $m$ be:

$$\mathbf{a}_m = (\rho_m, \hat{\phi}_m, \text{RMS}_m, \mu_m, \Delta_m)$$

where $\rho_m$ is spectral density, $\hat{\phi}_m$ is normalized flux, $\text{RMS}_m$ is the RMS envelope, $\mu_m$ is the flux modulator output, and $\Delta_m$ is the centroid pitch offset.

The grain parameter mapping for a new grain at time $m$ is:

| Grain parameter | Mapping | Rationale |
|---|---|---|
| Grain rate $\lambda$ | $5 + (1-\rho_m) \cdot P \cdot 35 + \hat{\phi}_m \cdot T \cdot 10 + (1-\mu_m) \cdot 1.5$ | **Inverse density**: sparse input → more grains |
| Grain length $\ell$ | $f_s \cdot [(0.2 - 0.18 \cdot \text{RMS}_m) \cdot J_\ell]$ | Loud → shorter grains; quiet → longer grains |
| Pitch spread $\sigma_r$ | $1 + 5\hat{\phi}_m$ semitones | Transients → wider pitch scatter |
| Pitch center | $\mathcal{N}(0, \sigma_r) + \Delta_m$ | Centroid shifts pitch center |
| Pan spread | $0.2 + 0.6\rho_m$ | Dense/bright input → wider stereo |
| Amplitude | $0.3 + 0.5P + 0.2\hat{\phi}_m T$ | Presence scales volume; transients boost |

where $P \in [0,1]$ is the Presence parameter, $T \in [0,1]$ is the Tension parameter, and $J_\ell \sim \mathcal{U}(0.7, 1.3)$ is a randomization factor.

### 6.2 One-Pole IIR Smoothing

Raw analysis features contain high-frequency fluctuations that would cause audible artifacts if applied directly to grain parameters ("zipper noise"). We smooth each feature with a **one-pole IIR low-pass filter**:

$$\tilde{a}[m] = \tilde{a}[m-1] + \alpha \cdot (a[m] - \tilde{a}[m-1])$$

This can be rewritten as:

$$\tilde{a}[m] = (1 - \alpha) \cdot \tilde{a}[m-1] + \alpha \cdot a[m]$$

which is a **convex combination** of the previous smoothed value and the new raw value.

**Transfer function analysis:** In the z-domain, this filter has the transfer function:

$$H(z) = \frac{\alpha}{1 - (1-\alpha)z^{-1}}$$

This is a first-order IIR low-pass filter with a single pole at $z = 1 - \alpha$. The -3 dB cutoff frequency is:

$$f_c = \frac{f_{\text{update}}}{2\pi} \cdot \arccos\left(\frac{2 - \alpha^2 \cdot (1-\alpha)^{-1} - 1}{2(1-\alpha)}\right)$$

For practical purposes, the smoothing coefficient is computed from a desired time constant $\tau$:

$$\alpha = 1 - e^{-1/(\tau \cdot f_{\text{update}})}$$

where $f_{\text{update}} = f_s / N$ is the FFT frame rate (about 43 frames/sec at 44100 Hz with $N = 1024$).

**Time constants used:**

| Feature | Time constant $\tau$ | $\alpha$ (at 44.1 kHz) | Rationale |
|---|---|---|---|
| Spectral density | 80 ms | 0.27 | Responds to phrases, not individual notes |
| Spectral flux | 10 ms | 0.90 | Must catch transients quickly |
| Flux modulator | 2000 ms | 0.012 | Tracks the slow energy arc of the music |
| Harmonic centroid | 100 ms | 0.22 | Responds to timbral shifts, ignores vibrato |

### 6.3 Flux Modulator: Long-Term Energy Tracker

The flux modulator applies the same one-pole IIR filter to the flux signal, but with a much larger time constant ($\tau = 2$ s):

$$\mu_m = \mu_{m-1} + \alpha_\mu \cdot (\hat{\phi}_m - \mu_{m-1})$$

This produces a signal that rises during busy sections (many transients) and falls during calm sections. It acts as a **narrative tracker** — capturing the energy arc of the music over multi-second timescales.

**Mathematical property:** The output $\mu_m$ is the **exponentially weighted moving average** (EWMA) of the flux signal, with decay rate $(1 - \alpha_\mu)$. The effective window length (number of frames contributing significantly) is approximately $1/\alpha_\mu \approx 86$ frames $\approx 2$ seconds.

---

## 7. Effects: Wavefolder and Feedback Delay

### 7.1 Wavefolder (Fold Effect)

The wavefolder applies a nonlinear transformation to the grain output. Given input sample $x$ and drive parameter $d \in [1, 4]$:

$$y = \sin(\pi \cdot x \cdot d)$$

**Harmonic analysis:** For a sinusoidal input $x = A\sin(\omega t)$, the output involves the **Bessel function expansion**:

$$\sin(\pi d A \sin(\omega t)) = 2\sum_{k=0}^{\infty} J_{2k+1}(\pi d A) \cdot \sin((2k+1)\omega t)$$

where $J_n$ is the Bessel function of the first kind. This shows that the wavefolder generates **odd harmonics** (3rd, 5th, 7th...) whose amplitudes are controlled by $d$ and the input level $A$. Higher drive produces more harmonics.

**Dry/wet blending:** The final output is a linear interpolation controlled by the Fold amount $F \in [0, 1]$:

$$y_{\text{out}} = (1 - F) \cdot x + F \cdot \sin(\pi x d)$$

where $d = 1 + 3F$ maps the Fold knob to the drive range.

### 7.2 Stereo Feedback Delay (Blur Effect)

The Blur effect is a stereo delay with filtered feedback, creating a decaying echo pattern.

**Per-channel model:** For channel $c \in \{L, R\}$ with delay length $D_c$ samples:

$$\text{delay}_c[n] = x[n] + g \cdot \text{LP}(\text{delay}_c[n - D_c])$$

$$y_c[n] = x[n] + w \cdot \text{delay}_c[n - D_c]$$

where:
- $g$ is the feedback gain ($g = 0.7w$, where $w$ is the Blur amount)
- $D_L = \lfloor 0.080 \cdot f_s \rfloor$, $D_R = \lfloor 0.113 \cdot f_s \rfloor$ (different delay times for stereo width)
- $\text{LP}(\cdot)$ is a first-order low-pass filter in the feedback path

**Feedback low-pass filter:** The filter in the feedback path makes each echo progressively darker (less high-frequency content), mimicking the absorption of sound in physical spaces:

$$\text{LP}(x[n]) = (1 - \beta) \cdot x[n] + \beta \cdot \text{LP}(x[n-1])$$

where:

$$\beta = e^{-2\pi f_c / f_s}$$

and $f_c = 3000$ Hz is the cutoff frequency.

**Stability condition:** The system is stable (echoes decay rather than grow) if and only if:

$$|g| < 1$$

In our implementation, $g_{\max} = 0.7 \cdot 1.0 = 0.7 < 1$, so stability is guaranteed for all parameter settings. The energy of the $n$-th echo is proportional to $g^n$, which decays geometrically. After $k$ echoes, the level is reduced by $20k\log_{10}(g)$ dB. At $g = 0.7$, each echo is $-3.1$ dB below the previous one.

---

## 8. Stereo Panning Model

Each grain is assigned a pan position $p_i \in [-1, 1]$. We use the **equal-power panning law**, which maintains constant perceived loudness as a source moves across the stereo field.

The left and right gains are:

$$g_L = \cos\left(\frac{\pi}{4}(1 + p_i)\right), \quad g_R = \sin\left(\frac{\pi}{4}(1 + p_i)\right)$$

This satisfies the **constant power constraint**:

$$g_L^2 + g_R^2 = \cos^2(\theta) + \sin^2(\theta) = 1$$

for any pan position, by the Pythagorean trigonometric identity. This ensures that a grain panned to the center ($p_i = 0$) has the same perceived loudness as one panned hard left ($p_i = -1$) or hard right ($p_i = 1$).

**Alternative (linear) panning** uses $g_L = (1-p)/2$, $g_R = (1+p)/2$, which is computationally simpler but causes a $-3$ dB dip at center. Equal-power panning avoids this.

---

## 9. System Stability and Convergence Analysis

### 9.1 Smoothing Filter Stability

All one-pole IIR filters used for CV smoothing have the form $\tilde{a}[m] = (1-\alpha)\tilde{a}[m-1] + \alpha \cdot a[m]$ with $\alpha \in (0, 1)$.

The pole is at $z = 1 - \alpha \in (0, 1)$, which lies **strictly inside the unit circle** in the z-plane. Therefore all smoothing filters are:
- **BIBO stable** (Bounded Input, Bounded Output): if $|a[m]| \leq M$ for all $m$, then $|\tilde{a}[m]| \leq M$
- **Convergent**: $\tilde{a}[m] \to a_\infty$ as $m \to \infty$ if $a[m] \to a_\infty$

**Proof of BIBO stability:** By induction. Assume $|\tilde{a}[m-1]| \leq M$ and $|a[m]| \leq M$. Then:

$$|\tilde{a}[m]| = |(1-\alpha)\tilde{a}[m-1] + \alpha \cdot a[m]| \leq (1-\alpha)M + \alpha M = M$$

### 9.2 Justification for No FFT Overlap

Traditional spectral analysis uses 50% overlap ($H = N/2$) for better time resolution. We use $H = N$ (no overlap) because:

1. **Our features are smoothed anyway.** The fastest smoother (flux, $\tau = 10$ ms) has an effective bandwidth of $\sim 16$ Hz. The frame rate at $H = N$ is $f_s / N \approx 43$ Hz, which is already above the Nyquist rate for a 16 Hz signal. Overlapping would double the frame rate to 86 Hz, but the smoother would filter out the extra temporal detail.

2. **CPU budget.** No overlap halves the FFT computation cost. In a real-time audio context where every microsecond counts, this is significant (see Section 10).

### 9.3 Feedback Delay Stability

As shown in Section 7.2, the feedback gain satisfies $|g| \leq 0.7 < 1$ for all parameter settings. The z-transform of the delay-feedback system (without the LP filter) is:

$$H(z) = \frac{1}{1 - g \cdot z^{-D}}$$

The poles are at $z = g^{1/D} \cdot e^{j2\pi k/D}$ for $k = 0, \ldots, D-1$. Since $|g|^{1/D} < 1$ for all $D$ when $|g| < 1$, all poles are inside the unit circle, confirming BIBO stability.

The low-pass filter in the feedback path further reduces the loop gain at high frequencies, providing additional stability margin.

---

## 10. Computational Complexity

Real-time audio processing imposes a strict deadline: all computation for a buffer of $B$ samples must complete within $B / f_s$ seconds. At $f_s = 44100$ Hz and $B = 512$, the deadline is $\approx 11.6$ ms.

### 10.1 Per-Block Operations

| Operation | Cost per block | Notes |
|---|---|---|
| Ring buffer write | $\mathcal{O}(B)$ | Simple copy |
| FFT accumulation | $\mathcal{O}(B)$ | Copy into accumulation buffer |
| FFT (when triggered) | $\mathcal{O}(N \log N)$ | $N = 1024$, occurs every $N/B$ blocks |
| Feature extraction | $\mathcal{O}(K)$ | Linear scan of 513 bins |
| CV smoothing | $\mathcal{O}(1)$ | 5 scalar operations |
| Grain scheduling | $\mathcal{O}(G_{\max})$ | Scan 32 slots for inactive |
| Grain rendering | $\mathcal{O}(B \cdot G_{\text{active}})$ | Per-sample, per-grain |
| Wavefolder | $\mathcal{O}(B)$ | Per-sample sin() call |
| Feedback delay | $\mathcal{O}(B)$ | Per-sample |
| Dry/wet mix | $\mathcal{O}(B)$ | Per-sample |

### 10.2 Dominant Cost

The **grain rendering loop** dominates: for each of $B$ output samples, we iterate over up to $G_{\max} = 32$ active grains. Each grain requires:
- One ring buffer read with linear interpolation (2 multiplies, 1 add)
- One window lookup (1 array access)
- One panning computation (2 multiplies using precomputed sin/cos)
- One accumulation (1 add per channel)

Total: approximately $7B \cdot G_{\text{active}}$ floating-point operations per block. At $B = 512$ and $G_{\text{active}} = 32$: $\sim 114,688$ FLOPs per block, or $\sim 9.9$ MFLOPS continuous. Modern CPUs deliver $\sim 10$ GFLOPS, so this is well within budget ($< 0.1\%$ of a single core).

### 10.3 Memory Footprint

| Component | Size | Notes |
|---|---|---|
| Ring buffer | $2 \times 384,000 \times 4$ bytes = 3.07 MB | Stereo, max 192 kHz |
| Hann window (grain) | $22,050 \times 4$ bytes = 86 KB | Precomputed |
| Hann window (FFT) | $1,024 \times 4$ bytes = 4 KB | Precomputed |
| FFT buffers | $3 \times 1,024 \times 4$ bytes = 12 KB | accum, prev, curr magnitudes |
| Delay buffers | $2 \times 96,000 \times 4$ bytes = 750 KB | Stereo |
| Grain pool | $32 \times 28$ bytes = 896 bytes | Fixed struct array |
| **Total** | **~3.9 MB** | |

All memory is allocated at construction time. Zero allocations occur during audio processing.

---

## 11. References

1. **Gabor, D.** (1947). "Acoustical Quanta and the Theory of Hearing." *Nature*, 159(4044), 591-594. — The foundational paper on time-frequency decomposition using "acoustic quanta" (grains).

2. **Roads, C.** (2001). *Microsound*. MIT Press. — The comprehensive reference on granular synthesis theory, practice, and aesthetics.

3. **Dixon, S.** (2006). "Onset Detection Revisited." *Proceedings of the 9th International Conference on Digital Audio Effects (DAFx-06)*. — Spectral flux for onset detection, including the half-rectified variant.

4. **Dattorro, J.** (1997). "Effect Design, Part 1: Reverberator and Other Filters." *Journal of the Audio Engineering Society*, 45(9), 660-684. — Reference for feedback delay network reverb design.

5. **Smith, J.O.** (2007). *Mathematics of the Discrete Fourier Transform (DFT) with Audio Applications*. W3K Publishing. — Rigorous treatment of the DFT, windowing, and spectral analysis.

6. **Oppenheim, A.V. & Schafer, R.W.** (2009). *Discrete-Time Signal Processing*, 3rd Edition. Pearson. — Standard reference for z-transforms, filter stability, and IIR systems.

7. **Puckette, M.** (2007). *The Theory and Technique of Electronic Music*. World Scientific. — Granular synthesis implementation, ring buffers, and real-time audio processing.

8. **Zölzer, U.** (2011). *DAFX: Digital Audio Effects*, 2nd Edition. Wiley. — Waveshaping, delay effects, and modulation techniques for audio processing.
