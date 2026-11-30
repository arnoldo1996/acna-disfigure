#include "EditHistory.h"

namespace acna
{

EditHistory::EditHistory (int maximumStatesToKeep, size_t maximumBytesToKeep)
    : maximumStates (juce::jmax (2, maximumStatesToKeep)),
      maximumBytes (juce::jmax ((size_t) 1024, maximumBytesToKeep))
{
}

void EditHistory::reset (SampleBufferPtr buffer, TimeSelection selection, juce::String label)
{
    states.clear();
    index = -1;

    if (buffer != nullptr)
        states.push_back ({ std::move (buffer), selection, std::move (label) });

    index = (int) states.size() - 1;
}

bool EditHistory::commit (SampleBufferPtr buffer, TimeSelection selection, juce::String label)
{
    if (buffer == nullptr)
        return false;

    if (index + 1 < (int) states.size())
        states.erase (states.begin() + (index + 1), states.end());

    states.push_back ({ std::move (buffer), selection, std::move (label) });
    index = (int) states.size() - 1;

    trimToLimit();
    return true;
}

void EditHistory::trimToLimit()
{
    auto stateBytes = [] (const EditSnapshot& state)
    {
        if (state.buffer == nullptr)
            return (size_t) 0;

        return (size_t) state.buffer->getNumSamples()
             * (size_t) juce::jmax (1, state.buffer->getNumChannels())
             * sizeof (float);
    };

    size_t totalBytes = 0;

    for (const auto& state : states)
        totalBytes += stateBytes (state);

    // Drop the oldest states first, but always keep the origin and the latest.
    while (states.size() > 2
           && ((int) states.size() > maximumStates || totalBytes > maximumBytes))
    {
        totalBytes -= stateBytes (states.front());
        states.erase (states.begin());
        index = juce::jmax (0, index - 1);
    }
}

bool EditHistory::undo()
{
    if (! canUndo())
        return false;

    --index;
    return true;
}

bool EditHistory::redo()
{
    if (! canRedo())
        return false;

    ++index;
    return true;
}

juce::String EditHistory::getUndoLabel() const
{
    return canUndo() ? states[(size_t) index].label : juce::String();
}

juce::String EditHistory::getRedoLabel() const
{
    return canRedo() ? states[(size_t) index + 1].label : juce::String();
}

} // namespace acna
