#include "SoundPlayer.h"
#include "Game.h"
#include <algorithm>
#include <iostream>

SoundPlayer::SoundPlayer()
{
    constexpr const char* names[]={"order","turn","bow","metal","heavy","blast"};
    last.fill(-1);
    for (int i=0; i<Count; ++i) {
        const auto path="data/audio/"+std::string(names[i])+".wav";
        if (!clips[i].loadFromFile(path)) std::cerr<<"Missing effect "<<path<<'\n';
    }
}

void SoundPlayer::play(Clip clip, float volume, float pitch)
{
    const float now=clock.getElapsedTime().asSeconds();
    if (now-last[clip]<.085f || !clips[clip].getSampleCount()) return;
    for (auto& voice : voices) {
        if (voice && voice->getStatus()!=sf::SoundSource::Status::Stopped) continue;
        voice.emplace(clips[clip]);
        voice->setVolume(volume);
        voice->setPitch(pitch);
        voice->play();
        last[clip]=now;
        break;
    }
}

void SoundPlayer::sync(Game& g)
{
    if (generation!=g.pathGeneration) { generation=g.pathGeneration; previous=0; }
    if (!g.audioEnabled) {
        for (auto& v : voices) if (v && v->getStatus()!=sf::SoundSource::Status::Stopped) v->stop();
    } else {
        if (g.cue==Game::Cue::Order) play(Order,33);
        if (g.cue==Game::Cue::Turn) play(Turn,57);
        // A paused frame never crosses a cue twice. Group coincident volleys.
        const auto crossed=[&](float t){ return previous<t && t<=g.gameTimeSeconds; };
        using Style=AttackEffectStyle;
        const float gain=g.turnBased ? 1.f : .58f;
        for (const auto& a : g.effects.attacks) {
            if (a.secondary) continue;
            const float pitch=1.f+.025f*((a.sourceId+3*a.targetId)%5-2);
            if (a.style==Style::Arrow && crossed(a.startTime+a.release)) play(Bow,72*gain,pitch);
            if (a.style==Style::Shell && crossed(a.startTime+a.release)) play(Blast,75*gain,pitch);
            if (!crossed(a.hitTime())) continue;
            switch (a.style) {
            case Style::Arrow: play(Order,45*gain,.72f*pitch); break;
            case Style::Shell: play(Heavy,48*gain,.8f*pitch); break;
            case Style::Heavy: play(Heavy,77*gain,pitch); break;
            case Style::Charge: play(Heavy,63*gain,1.18f*pitch); play(Metal,36*gain,.9f); break;
            case Style::Slash: play(Metal,63*gain,pitch); break;
            case Style::Beam: play(Bow,42*gain,.78f); break;
            }
        }
    }
    previous=g.gameTimeSeconds;
    g.cue=Game::Cue::None;
}
