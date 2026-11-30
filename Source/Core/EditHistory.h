#pragma once

#include "AcnaTypes.h"

#include <vector>

namespace acna
{

//==============================================================================
/** One restorable point in the edit timeline.

    Because SampleBuffers are immutable and shared, keeping a full state per
    edit is cheap for undo purposes: the undo stacks point at the same audio the
    engines already read, and only the edited result is new.
*/
struct EditSnapshot
{
    SampleBufferPtr buffer;
    TimeSelection selection;
    juce::String label;
};

//==============================================================================
/** Linear undo/redo timeline of waveform edits.

    Message-thread only. The audio thread is never asked to walk this structure;
    it is handed an immutable buffer pointer instead.
*/
class EditHistory
{
public:
    explicit EditHistory (int maximumStates = 64, size_t maximumBytes = 512ull * 1024ull * 1024ull);

    void reset (SampleBufferPtr buffer, TimeSelection selection, juce::String label = "SOURCE");

    /** Records a completed edit. Discards any redo branch. */
    bool commit (SampleBufferPtr buffer, TimeSelection selection, juce::String label);

    bool undo();
    bool redo();

    bool canUndo() const noexcept { return index > 0; }
    bool canRedo() const noexcept { return index + 1 < (int) states.size(); }

    juce::String getUndoLabel() const;
    juce::String getRedoLabel() const;

    int getUndoDepth() const noexcept { return index; }
    int getRedoDepth() const noexcept { return (int) states.size() - index - 1; }

    const EditSnapshot& getCurrent() const noexcept { return states[(size_t) index]; }
    bool isEmpty() const noexcept { return states.empty(); }

    int getMaximumStates() const noexcept { return maximumStates; }

private:
    void trimToLimit();

    std::vector<EditSnapshot> states;
    int index = -1;
    int maximumStates = 64;
    size_t maximumBytes = 512ull * 1024ull * 1024ull;
};

} // namespace acna
