#ifndef OSC_BAR_H
#define OSC_BAR_H

namespace osc {

// One bar for all commands, never back
class Bar
{
public:
    // Of the process; total 0: only one
    void stage(int done, int total);
    // Of the stage; total 0: the last stays
    // part: what command() adds; 0: nothing
    void step(int done, int total, int part = 0);
    // Of the command, as the reader counts
    void command(int done, int total);

    // total 0: nothing counted yet
    int done() const { return m_shown.done; }
    int total() const { return m_shown.total; }

private:
    struct Count
    {
        int done = 0;
        int total = 0;
    };
    void show();

    Count m_stage;
    Count m_step;
    Count m_command;
    Count m_shown;
    int m_part = 0;
};

} // namespace osc

#endif // OSC_BAR_H
