#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

static File appDir() { return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("StemDrop"); }

struct Processor : AudioProcessor
{
    ChildProcess job;
    File outDir;

    Processor() : AudioProcessor(BusesProperties().withInput("In", AudioChannelSet::stereo())
                                                  .withOutput("Out", AudioChannelSet::stereo())) {}
    String start(const File& song)
    {
        if (job.isRunning()) return "Ya hay una cancion en proceso";
        auto python = appDir().getChildFile("venv/Scripts/python.exe");
        if (! python.existsAsFile()) return "Falta el motor: ejecuta instalar.bat";
        outDir = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("StemDrop")
                    .getChildFile(song.getFileNameWithoutExtension() + Time::getCurrentTime().formatted(" %Y%m%d-%H%M%S"));
        outDir.createDirectory();
        StringArray cmd { python.getFullPathName(), appDir().getChildFile("engine.py").getFullPathName(),
                          song.getFullPathName(), outDir.getFullPathName() };
        return job.start(cmd, 0) ? "Iniciando..." : "No se pudo iniciar el motor";
    }

    const String getName() const override { return "StemDrop"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(AudioBuffer<float>&, MidiBuffer&) override {}   // deja pasar el audio
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock& d) override { auto s = outDir.getFullPathName(); d.replaceAll(s.toRawUTF8(), s.getNumBytesAsUTF8()); }
    void setStateInformation(const void* d, int n) override
    {
        auto s = String::fromUTF8((const char*) d, n);
        if (File::isAbsolutePath(s)) outDir = File(s);
    }
};

struct DragAll : Label
{
    std::function<void()> onStart;
    void mouseDrag(const MouseEvent& e) override { if (e.getDistanceFromDragStart() > 5 && onStart) onStart(); }
};

struct Editor : AudioProcessorEditor, FileDragAndDropTarget, DragAndDropContainer, ListBoxModel, Timer
{
    Processor& proc;
    TextButton open { "Cargar cancion (o sueltala aqui)" };
    Label status;
    ListBox list { {}, this };
    DragAll all;
    Array<File> stems;
    std::unique_ptr<FileChooser> chooser;
    bool dragging = false;

    Editor(Processor& p) : AudioProcessorEditor(p), proc(p)
    {
        for (auto* c : std::initializer_list<Component*> { &open, &status, &list, &all }) addAndMakeVisible(c);
        list.setMultipleSelectionEnabled(true);
        all.setText(":: ARRASTRA DESDE AQUI TODOS LOS STEMS ::", dontSendNotification);
        all.setJustificationType(Justification::centred);
        all.setColour(Label::backgroundColourId, Colours::darkorange);
        all.onStart = [this] { drag(stems); };
        open.onClick = [this]
        {
            chooser = std::make_unique<FileChooser>("Elige una cancion", File(), "*.wav;*.mp3;*.flac;*.ogg;*.m4a");
            chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                 [this](const FileChooser& fc) { if (fc.getResult().existsAsFile()) load(fc.getResult()); });
        };
        setSize(520, 500);
        startTimer(500);
    }

    void load(const File& f) { stems.clear(); list.updateContent(); status.setText(proc.start(f), dontSendNotification); }

    void drag(const Array<File>& files)
    {
        if (dragging || files.isEmpty()) return;
        StringArray paths;
        for (auto& f : files) paths.add(f.getFullPathName());
        dragging = true;
        Component::SafePointer<Editor> safe(this);
        if (! performExternalDragDropOfFiles(paths, false, this, [safe] { if (safe != nullptr) safe->dragging = false; }))
            dragging = false;
    }

    void timerCallback() override
    {
        if (! proc.outDir.isDirectory()) return;
        auto s = proc.outDir.getChildFile("status.txt").loadFileAsString();
        auto info = proc.outDir.getChildFile("info.txt").loadFileAsString();
        if (s == "LISTO")
        {
            status.setText(info, dontSendNotification);
            auto found = proc.outDir.findChildFiles(File::findFiles, false, "*.wav");
            found.sort();
            if (found != stems) { stems = found; list.updateContent(); repaint(); }
        }
        else if (s.isNotEmpty())
            status.setText(proc.job.isRunning() || s.startsWith("ERROR") ? s : "El proceso se detuvo: mira log.txt", dontSendNotification);
    }

    int getNumRows() override { return stems.size(); }
    void paintListBoxItem(int row, Graphics& g, int w, int h, bool selected) override
    {
        if (row >= stems.size()) return;
        if (selected) g.fillAll(Colours::darkslateblue);
        g.setColour(Colours::white);
        g.drawText(stems[row].getFileNameWithoutExtension(), 8, 0, w - 8, h, Justification::centredLeft);
    }
    void listBoxItemClicked(int, const MouseEvent&) override {}
    var getDragSourceDescription(const SparseSet<int>&) override { return {}; }
    bool mayDragToExternalWindows() const override { return true; }
    void backgroundClicked(const MouseEvent&) override { list.deselectAllRows(); }

    // Arrastrar filas seleccionadas fuera del plugin
    void mouseDrag(const MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 6) return;
        Array<File> sel;
        for (int i = 0; i < stems.size(); ++i) if (list.isRowSelected(i)) sel.add(stems[i]);
        drag(sel);
    }
    void visibilityChanged() override {}
    void parentHierarchyChanged() override { list.addMouseListener(this, true); }

    bool isInterestedInFileDrag(const StringArray& f) override { return ! dragging && File(f[0]).hasFileExtension("wav;mp3;flac;ogg;m4a"); }
    void filesDropped(const StringArray& f, int, int) override { load(File(f[0])); }

    void paint(Graphics& g) override { g.fillAll(Colour(0xff1e1f26)); }
    void resized() override
    {
        auto r = getLocalBounds().reduced(10);
        open.setBounds(r.removeFromTop(40));
        status.setBounds(r.removeFromTop(40));
        all.setBounds(r.removeFromBottom(50));
        r.removeFromBottom(8);
        list.setBounds(r);
    }
};

AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
