// Minimal UkeItAudioProcessor Wiring for UkeIt::StrumEngine::UkeItCookIslandsStrummer
// 1. Add member to UkeItAudioProcessor.h:
//      #include "StrumEngine/UkeItCookIslandsStrummer.h"
//      UkeIt::StrumEngine::UkeItCookIslandsStrummer cookIslandsStrummer;
// 2. Merge UkeItCookIslandsStrummer::createParameterLayout() into APVTS and call:
//      cookIslandsStrummer.bindParameters (apvts);
// 3. In prepareToPlay(sampleRate, samplesPerBlock):
//      cookIslandsStrummer.prepare (sampleRate, samplesPerBlock);
// 4. In processBlock(buffer, midiMessages):
//      cookIslandsStrummer.processBlock (buffer, midiMessages, getPlayHead());
