#include "PluginEditor.h"
#include "MidiLearnIcon.h"
#include "SamplerShareFiles.h"
#include "SamplerEnvelopePreview.h"
#include "ThemeHex.h"
#include <optional>
#include <vector>
#include <algorithm>
#include <BinaryData.h>
#include <functional>
#include <cmath>

namespace
{
using namespace samplerTheme;
using Rect = juce::Rectangle<int>;
// Compact bold typography for Sampler's main canvas. Keep painting and
// text hit-testing on the same metrics; the floating theme editor is separate.
constexpr float valueFontSize = 10.5f;
constexpr float filenameFontSize = 10.0f;
constexpr float masterValueFontSize = 10.0f;
constexpr float helpFontSize = 10.5f;
constexpr float stepValueFontSize = 10.0f;
juce::Colour colour(const Palette& p, Role role) { return juce::Colour(p[role]); }
void textAt(juce::Graphics& g, const juce::String& text, Rect b, juce::Colour c,
            float size = 11.0f, bool bold = false, juce::Justification align = juce::Justification::centred)
{
    g.setColour(c);
    g.setFont(juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)));
    g.drawFittedText(text, b, align, 1);
}
// Custom-drawn controls use the same font and geometry for painting and input.
Rect visibleText(Rect b, const juce::String& label, float size, bool bold=false, bool left=false)
{
    const juce::Font font(juce::FontOptions(size,bold?juce::Font::bold:juce::Font::plain));
    const int w=std::min(b.getWidth(),static_cast<int>(std::ceil(juce::GlyphArrangement::getStringWidth(font,label))));
    const int h=std::min(b.getHeight(),static_cast<int>(std::ceil(font.getHeight())));
    return {left?b.getX():b.getX()+(b.getWidth()-w)/2,b.getY()+(b.getHeight()-h)/2,w,h};
}
float dialRadius(Rect b) { return static_cast<float>(std::min(b.getWidth(),b.getHeight()))*.40f+2.f; }
bool dialHit(Rect b,juce::Point<int> p,const juce::String& title,const juce::String& readout)
{
    const auto heading=b.removeFromTop(14), footer=b.removeFromBottom(14);
    const auto centre=b.toFloat().getCentre();
    const float radius=dialRadius(b)+1.f;
    return visibleText(heading,title,10.5f,true).contains(p) || visibleText(footer,readout,valueFontSize,true).contains(p)
        || centre.getDistanceFrom(p.toFloat())<=radius;
}
// Same visible LED-to-text span as Template's LedLabelToggle, without unused cell width.
bool ledLabelHit(juce::Point<int> p,Rect led,Rect label,const juce::String& name,float fontSize)
{
    const auto textBounds=visibleText(label,name,fontSize,true,true);
    return Rect(led.getX(),std::min(led.getY(),textBounds.getY()),textBounds.getRight()-led.getX(),std::max(led.getBottom(),textBounds.getBottom())-std::min(led.getY(),textBounds.getY())).contains(p);
}
void panelAt(juce::Graphics& g, Rect b, const Palette& p, Role role = panel, float radius = 5.0f)
{
    g.setColour(colour(p, role)); g.fillRoundedRectangle(b.toFloat(), radius);
    g.setColour(colour(p, border)); g.drawRoundedRectangle(b.toFloat().reduced(0.5f), radius, 1.0f);
}
void boxAt(juce::Graphics& g, Rect b, const Palette& p, const juce::String& name, Role ink = value)
{
    panelAt(g, b, p, inset, 3.0f); textAt(g, name, b.reduced(2), colour(p, ink), 10.0f, true);
}
// Header mode buttons and sample toggles share the same tinted fill and outline.
void modeButtonAt(juce::Graphics& g, Rect b, const Palette& p, Role indicator, bool selected, bool highlighted = false)
{
    panelAt(g,b,p,inset,3.f);
    if (selected || highlighted)
    {
        g.setColour(colour(p,indicator).withAlpha(selected ? .19f : .09f));
        g.fillRoundedRectangle(b.toFloat().reduced(1),3.f);
    }
    if (selected)
    {
        g.setColour(colour(p,indicator));
        g.drawRoundedRectangle(b.toFloat().reduced(.5f),3.f,1.f);
    }
}
// Shared dial drawing for parameter-bound and future controls.
void dialAt(juce::Graphics& g, Rect b, const Palette& p, Role indicator,
            const juce::String& title, const juce::String& readout, float normalised = 0.5f,
            Role bodyRole = knob, Role trackRole = track)
{
    textAt(g, title, b.removeFromTop(14), colour(p, text), 10.5f, true);
    auto readoutBounds = b.removeFromBottom(14);
    const float r = dialRadius(b);
    const auto centre = b.toFloat().getCentre();
    const float start = juce::MathConstants<float>::pi * 1.25f;
    const float end = juce::MathConstants<float>::pi * 2.75f;
    const float angle = start + normalised * (end - start);
    auto arc = [&](float a, float z, juce::Colour ink)
    {
        juce::Path path; path.addCentredArc(centre.x, centre.y, r, r, 0.0f, a, z, true);
        g.setColour(ink); g.strokePath(path, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arc(start, end, colour(p, trackRole));
    if (normalised > 0.0f) arc(start, angle, colour(p, indicator));
    g.setColour(colour(p, bodyRole)); g.fillEllipse(centre.x-r*.72f, centre.y-r*.72f, r*1.44f, r*1.44f);
    g.setColour(colour(p, indicator));
    g.drawLine(centre.x, centre.y, centre.x+std::sin(angle)*r*.58f, centre.y-std::cos(angle)*r*.58f, 2.0f);
    textAt(g, readout, readoutBounds, colour(p, value), valueFontSize, true);
}
class ThemeLook final : public juce::LookAndFeel_V4
{
public:
    explicit ThemeLook(bool zoom=false) : zoomPopup(zoom) {}
    void update(const Palette& p)
    {
        palette = p;
        setColour(juce::PopupMenu::backgroundColourId, colour(p, inset));
        setColour(juce::PopupMenu::textColourId, colour(p, value));
        if(zoomPopup) setColour(juce::PopupMenu::headerTextColourId, colour(p, value));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, colour(p, panel));
        setColour(juce::PopupMenu::highlightedTextColourId, colour(p, value));
        setColour(juce::ComboBox::backgroundColourId, colour(p, inset));
        setColour(juce::ComboBox::outlineColourId, colour(p, border));
        setColour(juce::ComboBox::textColourId, colour(p, value));
        setColour(juce::ComboBox::arrowColourId, colour(p, text));
        setColour(juce::TextButton::buttonColourId, colour(p, inset));
        setColour(juce::TextButton::textColourOffId, colour(p, value));
        setColour(juce::ColourSelector::backgroundColourId, colour(p, panel));
        setColour(juce::ColourSelector::labelTextColourId, colour(p, value));
        setColour(juce::Slider::textBoxTextColourId, colour(p, value));
        setColour(juce::Slider::textBoxBackgroundColourId, colour(p, inset));
        setColour(juce::Slider::textBoxOutlineColourId, colour(p, border));
    }
    juce::Font getPopupMenuFont() override { return juce::LookAndFeel_V4::getPopupMenuFont(); }
    void getIdealPopupMenuSectionHeaderSizeWithOptions(const juce::String& title, int standardHeight,
        int& idealWidth, int& idealHeight, const juce::PopupMenu::Options& options) override
    {
        if(!zoomPopup) { juce::LookAndFeel_V4::getIdealPopupMenuSectionHeaderSizeWithOptions(title,standardHeight,idealWidth,idealHeight,options); return; }
        const int rowHeight=options.getStandardItemHeight()>0?options.getStandardItemHeight():standardHeight;
        getIdealPopupMenuItemSizeWithOptions(title,false,rowHeight,idealWidth,idealHeight,options);
        if(rowHeight>0) idealHeight=rowHeight;
    }
    void drawPopupMenuSectionHeader(juce::Graphics& g,const Rect& area,const juce::String& title) override
    {
        if(!zoomPopup) { juce::LookAndFeel_V4::drawPopupMenuSectionHeader(g,area,title); return; }
        auto font=getPopupMenuFont();
        font.setHeight(juce::jmin(font.getHeight(),static_cast<float>(area.reduced(1).getHeight())/1.3f));
        g.setFont(font.boldened()); g.setColour(findColour(juce::PopupMenu::headerTextColourId));
        g.drawFittedText(title,area.reduced(12,0),juce::Justification::centredLeft,1,1.f);
    }
    void drawPopupMenuItem(juce::Graphics& g,const Rect& area,bool separator,bool enabled,bool highlighted,bool ticked,
        bool submenu,const juce::String& label,const juce::String& shortcut,const juce::Drawable* icon,const juce::Colour* ink) override
    {
        const auto bounds=zoomPopup?area.withTrimmedLeft(3).withTrimmedRight(3):area;
        juce::LookAndFeel_V4::drawPopupMenuItem(g,bounds,separator,enabled,highlighted,ticked,submenu,label,shortcut,icon,ink);
    }
    void drawPopupMenuBackground(juce::Graphics& g, int w, int h) override
    { g.fillAll(colour(palette, inset)); g.setColour(colour(palette, accent)); g.drawRect(0,0,w,h,zoomPopup?2:1); }
private:
    bool zoomPopup=false;
    Palette palette = factoryPalette();
};
// The colour selector owns the interactive sliders. Only its painted captions
// need a different font; preserve the native layout, colour maths and editing.
class ThemeColourSelector final : public juce::ColourSelector
{
public:
    explicit ThemeColourSelector(int flags) : juce::ColourSelector(flags) {}
    void paint(juce::Graphics& g) override
    {
        g.fillAll(findColour(juce::ColourSelector::backgroundColourId));
        for (int i=0; i<getNumChildComponents(); ++i)
            if (auto* slider = dynamic_cast<juce::Slider*>(getChildComponent(i)); slider != nullptr && slider->isVisible())
                textAt(g,slider->getName()+":",{0,slider->getY(),std::max(0,slider->getX()-8),slider->getHeight()},
                       findColour(juce::ColourSelector::labelTextColourId),12.5f,true,juce::Justification::centredRight);
    }
};
// Transparent hit target over the original native picker preview. The native
// preview remains visible at rest; the editor occupies its exact bounds only
// while editing. Paint the border above both states.
class ThemeHexPreview final : public juce::Component
{
public:
    std::function<void()> onEdit;
    void setOutline(juce::Colour c) { outline=c; repaint(); }
    void paintOverChildren(juce::Graphics& g) override
    { g.setColour(outline); g.drawRect(getLocalBounds(),1); }
    void mouseDown(const juce::MouseEvent& e) override
    { if(e.mods.isLeftButtonDown() && onEdit) onEdit(); }
private:
    juce::Colour outline;
};

class HeaderButton final : public juce::Button
{
public:
    enum Kind { logo, pages, settings };
    HeaderButton(Kind k, const juce::String& name, const Palette& p)
        : juce::Button(name), kind(k), palette(p) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paintButton(juce::Graphics& g, bool hover, bool down) override
    {
        if (kind == logo) return;
        auto b = getLocalBounds();
        const bool selected = getToggleState();
        modeButtonAt(g,b,palette,accent,selected,hover || down);
        auto ink = colour(palette,selected ? accent : value);
        g.setColour(ink);
        if (kind == pages)
        {
            // Two stacked sequencer grids; the active fill identifies the page.
            for (int y : {6, 16}) for (int x=5; x<22; x+=5)
                g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(y), 3, 5, .7f);
        }
        else
        {
            auto c = b.toFloat().getCentre();
            for (int i=0; i<8; ++i)
            {
                const auto a = i*juce::MathConstants<float>::twoPi/8.0f;
                g.drawLine(c.x+std::cos(a)*6, c.y+std::sin(a)*6,
                           c.x+std::cos(a)*9, c.y+std::sin(a)*9, 2.5f);
            }
            g.drawEllipse(c.x-6,c.y-6,12,12,2); g.drawEllipse(c.x-2,c.y-2,4,4,1.4f);
        }
    }
private:
    Kind kind;
    const Palette& palette;
};
}

class SamplerAudioProcessorEditor::Canvas final : public juce::Component, public juce::FileDragAndDropTarget
{
    enum class ShareKind { theme, pattern, midi, preset, collectedPreset };
    static bool isPreset(ShareKind kind) { return kind==ShareKind::preset || kind==ShareKind::collectedPreset; }
    class ChildHelpListener final : public juce::MouseListener
    {
    public:
        explicit ChildHelpListener(Canvas& c) : owner(c) {}
        void mouseMove(const juce::MouseEvent& e) override { owner.updateHelp(e); }
        void mouseEnter(const juce::MouseEvent& e) override { owner.updateHelp(e); }
    private:
        Canvas& owner;
    };
    class PresetBrowser final : public juce::Component, private juce::ListBoxModel
    {
        struct FolderRow { juce::File file; int depth; };
        class FolderModel final : public juce::ListBoxModel
        {
        public:
            explicit FolderModel(PresetBrowser& b) : browser(b) {}
            int getNumRows() override { return static_cast<int>(browser.folders.size())+1; }
            void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected) override
            {
                g.fillAll(colour(browser.owner.palette,selected?panel:inset));
                if(row==0) { textAt(g,"Favourites",{8,0,w-16,h},colour(browser.owner.palette,selected?accent:value),12,true,juce::Justification::centredLeft); return; }
                if(!juce::isPositiveAndBelow(row-1,static_cast<int>(browser.folders.size()))) return;
                const auto& item=browser.folders[static_cast<std::size_t>(row-1)];
                const int x=8+std::min(item.depth,10)*12;
                g.setColour(colour(browser.owner.palette,text));
                g.drawRect(x,7,11,9,1); g.drawLine(static_cast<float>(x),6.f,static_cast<float>(x+5),6.f,1.f);
                textAt(g,item.depth==0?juce::String("Presets"):item.file.getFileName(),{x+17,0,std::max(0,w-x-22),h},colour(browser.owner.palette,selected?accent:value),12,false,juce::Justification::centredLeft);
            }
            void selectedRowsChanged(int row) override { if(!browser.updating && row>=0) browser.selectFolder(row); }
            void listBoxItemClicked(int row,const juce::MouseEvent& e) override
            {
                if(e.mods.isPopupMenu() && row>0 && juce::isPositiveAndBelow(row-1,static_cast<int>(browser.folders.size())))
                    browser.owner.openPresetContext({},browser.folders[static_cast<std::size_t>(row-1)].file);
            }
        private:
            PresetBrowser& browser;
        };
    public:
        explicit PresetBrowser(Canvas& c) : owner(c), folderModel(*this)
        {
            foldersList.setModel(&folderModel); list.setModel(this);
            for(auto* l:{&foldersList,&list}) { l->setRowHeight(24); l->setMultipleSelectionEnabled(false); addAndMakeVisible(*l); }
            for(auto* button:{&menu,&favourite,&reload,&close}) addAndMakeVisible(*button);
            menu.onClick=[this]{owner.openPresetMenu();};
            favourite.onClick=[this]{toggleFavourite();};
            reload.onClick=[this]{refresh();};
            close.onClick=[this]{owner.showPresets(false);};
        }
        ~PresetBrowser() override { foldersList.setModel(nullptr); list.setModel(nullptr); }
        void open()
        {
            root=owner.processor.presetDirectory();
            if(root.createDirectory().failed()) { owner.shareStatus(ShareKind::preset,"Unable to create preset directory."); return; }
            if(folder==juce::File{})
            {
                const auto current=owner.processor.presetFile;
                folder=current.existsAsFile() && current.isAChildOf(root)?current.getParentDirectory():root;
            }
            refresh();
        }
        juce::File currentFolder() const
        {
            if(!showFavourites) return folder;
            const auto current=selectedFile();
            return current.existsAsFile()?current.getParentDirectory():root;
        }
        const juce::Array<juce::File>& visiblePresets() const { return entries; }
        void syncLoadedPreset()
        {
            const int selected=entries.indexOf(owner.processor.presetFile);
            if(selected>=0) list.selectRow(selected); else list.deselectAllRows();
            updateFavouriteButton(); list.repaint();
        }
        void updateColours()
        {
            for(auto* l:{&foldersList,&list}) {l->setColour(juce::ListBox::backgroundColourId,colour(owner.palette,inset)); l->repaint();}
            repaint();
        }
        void refresh()
        {
            if(root==juce::File{}) return;
            juce::ScopedValueSetter<bool> guard(updating,true);
            if(folder!=root && (!folder.isAChildOf(root) || !folder.isDirectory())) folder=root;
            folders.clear(); appendFolders(root,0);
            int row=1;
            for(std::size_t i=0;i<folders.size();++i) if(folders[i].file==folder) row=static_cast<int>(i)+1;
            foldersList.updateContent(); foldersList.selectRow(showFavourites?0:row);
            readFavourites(); refreshPresets(); updateColours();
        }
        void removeFavourite(const juce::File& file)
        {
            readFavourites();
            auto next=favourites;
            next.removeString(relative(file),true);
            if(next.size()!=favourites.size() && !writeFavourites(next))
                owner.shareStatus(ShareKind::preset,"Preset deleted; unable to update Favourites file.");
        }
        void resized() override
        {
            const int w=getWidth(),h=getHeight();
            menu.setBounds(8,8,92,26); favourite.setBounds(108,8,128,26); reload.setBounds(w-146,8,64,26); close.setBounds(w-74,8,66,26);
            foldersList.setBounds(8,58,240,h-66); list.setBounds(254,58,w-262,h-66);
        }
        void paint(juce::Graphics& g) override
        {
            panelAt(g,getLocalBounds(),owner.palette,panel,4);
            textAt(g,"PRESET BROWSER",{244,8,getWidth()-398,26},colour(owner.palette,value),12,true);
            textAt(g,"FOLDERS",{8,38,240,18},colour(owner.palette,text),10.5f,true,juce::Justification::centredLeft);
            const auto name=showFavourites?juce::String("Favourites"):folder==root?juce::String("Presets"):relative(folder);
            textAt(g,name+"  ("+juce::String(entries.size())+")",{254,38,getWidth()-262,18},colour(owner.palette,text),11,true,juce::Justification::centredLeft);
        }
        int getNumRows() override { return entries.size(); }
        void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected) override
        {
            if(!juce::isPositiveAndBelow(row,entries.size())) return;
            g.fillAll(colour(owner.palette,selected?panel:inset));
            const auto file=entries[row];
            if(favourites.contains(relative(file),true))
            {
                juce::Path star; star.addStar({10.f,static_cast<float>(h)*.5f},5,3.f,6.f); g.setColour(colour(owner.palette,active)); g.fillPath(star);
            }
            const bool loaded=file==owner.processor.presetFile;
            if(loaded) {g.setColour(colour(owner.palette,accent)); g.fillRect(0,0,2,h);}
            const auto name=showFavourites?relative(file).dropLastCharacters(7):file.getFileNameWithoutExtension();
            textAt(g,name,{20,0,w-27,h},colour(owner.palette,loaded?accent:value),12,loaded,juce::Justification::centredLeft);
        }
        void selectedRowsChanged(int) override { updateFavouriteButton(); }
        void listBoxItemClicked(int row,const juce::MouseEvent& e) override
        {
            if(!juce::isPositiveAndBelow(row,entries.size())) return;
            if(e.mods.isPopupMenu()) owner.openPresetContext(entries[row],showFavourites?entries[row].getParentDirectory():folder);
            else if(!e.mods.isMiddleButtonDown()) activate(row);
        }
        void backgroundClicked(const juce::MouseEvent& e) override { if(e.mods.isPopupMenu()) owner.openPresetContext({},showFavourites?juce::File{}:folder); }
        void returnKeyPressed(int row) override { activate(row); }
    private:
        static bool byName(const juce::File& a,const juce::File& b) { return a.getFileName().compareNatural(b.getFileName())<0; }
        void appendFolders(const juce::File& dir,int depth)
        {
            folders.push_back({dir,depth});
            juce::Array<juce::File> children; dir.findChildFiles(children,juce::File::findDirectories,false,"*");
            std::sort(children.begin(),children.end(),byName);
            for(const auto& child:children)
                if(!child.isSymbolicLink() && !child.getFileName().startsWithIgnoreCase("Sampler-Samples-")) appendFolders(child,depth+1);
        }
        void selectFolder(int row)
        {
            if(row==0) showFavourites=true;
            else if(juce::isPositiveAndBelow(row-1,static_cast<int>(folders.size()))) {showFavourites=false; folder=folders[static_cast<std::size_t>(row-1)].file;}
            else return;
            readFavourites(); refreshPresets();
        }
        juce::String relative(const juce::File& file) const { return file.getRelativePathFrom(root).replaceCharacter('\\','/'); }
        juce::File favouriteFile() const { return root.getParentDirectory().getChildFile("Settings").getChildFile("Favourites.xml"); }
        void readFavourites()
        {
            favourites.clear();
            if(auto xml=juce::XmlDocument::parse(favouriteFile()))
                if(xml->hasTagName("SamplerFavourites"))
                    for(auto* child=xml->getFirstChildElement();child!=nullptr;child=child->getNextElement())
                        if(child->hasTagName("Preset"))
                        {
                            const auto path=child->getStringAttribute("path");
                            if(path.isNotEmpty() && !juce::File::isAbsolutePath(path))
                            {
                                const auto file=root.getChildFile(path);
                                if(file.isAChildOf(root) && file.hasFileExtension(".preset") && !favourites.contains(relative(file),true)) favourites.add(relative(file));
                            }
                        }
        }
        bool writeFavourites(const juce::StringArray& next)
        {
            juce::XmlElement xml("SamplerFavourites");
            for(const auto& path:next) xml.createNewChildElement("Preset")->setAttribute("path",path);
            if(!samplerFiles::writeText(favouriteFile(),xml)) return false;
            favourites=next; return true;
        }
        juce::File selectedFile() const
        {
            const int row=list.getSelectedRow(); return juce::isPositiveAndBelow(row,entries.size())?entries[row]:juce::File{};
        }
        void updateFavouriteButton()
        {
            const auto file=selectedFile();
            favourite.setEnabled(file.existsAsFile());
            favourite.setButtonText(file.existsAsFile() && favourites.contains(relative(file),true)?"Remove Favourite":"Add Favourite");
        }
        void toggleFavourite()
        {
            const auto file=selectedFile(); if(!file.existsAsFile() || !file.isAChildOf(root)) return;
            readFavourites(); auto next=favourites; const auto path=relative(file);
            if(next.contains(path,true)) next.removeString(path,true); else next.add(path);
            if(!writeFavourites(next)) {owner.shareStatus(ShareKind::preset,"Unable to save Favourites."); return;}
            refreshPresets();
            const int row=entries.indexOf(file); if(row>=0) list.selectRow(row);
        }
        void refreshPresets()
        {
            entries.clear();
            if(showFavourites)
            {
                for(const auto& path:favourites) {const auto file=root.getChildFile(path); if(file.existsAsFile()) entries.addIfNotAlreadyThere(file);}
            }
            else if(folder.isDirectory()) folder.findChildFiles(entries,juce::File::findFiles,false,"*.preset");
            std::sort(entries.begin(),entries.end(),[](const juce::File& a,const juce::File& b){const int cmp=a.getFileName().compareNatural(b.getFileName());return cmp!=0?cmp<0:a.getFullPathName().compareNatural(b.getFullPathName())<0;});
            list.deselectAllRows(); list.updateContent();
            const int selected=entries.indexOf(owner.processor.presetFile);
            if(selected>=0) list.selectRow(selected);
            updateFavouriteButton(); list.repaint(); repaint();
        }
        void activate(int row)
        {
            if(!juce::isPositiveAndBelow(row,entries.size()) || owner.closing || owner.chooser || owner.overwriteWindow) return;
            const auto file=entries[row]; owner.loadShareFile(ShareKind::preset,0,file);
        }
        Canvas& owner; juce::File root,folder; bool showFavourites=false,updating=false;
        std::vector<FolderRow> folders; juce::Array<juce::File> entries; juce::StringArray favourites;
        FolderModel folderModel; juce::ListBox foldersList,list;
        juce::TextButton menu {"Preset Menu"},favourite {"Add Favourite"},reload {"Refresh"},close {"Close"};
    };
    class ThemeWindow final : public juce::Component, private juce::ChangeListener, private juce::ListBoxModel
    {
    public:
        ThemeWindow(Canvas& c) : owner(c), picker(juce::ColourSelector::showColourAtTop
             | juce::ColourSelector::showSliders | juce::ColourSelector::showColourspace)
        {
            addAndMakeVisible(scaledControls);
            scaledControls.setInterceptsMouseClicks(false,true);
            scaledControls.addAndMakeVisible(roleList); scaledControls.addAndMakeVisible(picker);
            scaledControls.addAndMakeVisible(hexPreview);
            hexPreview.setMouseCursor(juce::MouseCursor::IBeamCursor);
            hexPreview.onEdit=[this]{beginHex();};
            hexPreview.addChildComponent(hexEditor);
            hexEditor.setName("Hex colour"); hexEditor.setMultiLine(false);
            hexEditor.setReturnKeyStartsNewLine(false); hexEditor.setSelectAllWhenFocused(true);
            hexEditor.setJustification(juce::Justification::centred);
            hexEditor.setFont(juce::Font(juce::FontOptions(14.f,juce::Font::bold)));
            hexEditor.setPopupMenuEnabled(true);
            hexEditor.onTextChange=[this]{applyHex();};
            hexEditor.onReturnKey=[this]{finishHex();};
            hexEditor.onEscapeKey=[this]{finishHex();};
            hexEditor.onFocusLost=[this]{finishHex();};
            roleList.setModel(this);
            roleList.setRowHeight(26);
            roleList.setMultipleSelectionEnabled(false);
            roleList.updateContent();
            roleList.selectRow(0);
            for (auto* b : {&resetOne, &resetAll, &saveDefault, &load, &save, &saveAs, &close}) scaledControls.addAndMakeVisible(*b);
            picker.addChangeListener(this);
            resetOne.onClick = [this] { finishHex(); const auto i = selected(); owner.processor.setColour(i, roles[i].factory); owner.refresh(); refresh(); };
            resetAll.onClick = [this] { finishHex(); owner.processor.setPalette(factoryPalette()); owner.refresh(); refresh(); };
            saveDefault.onClick = [this] { finishHex(); owner.help = owner.processor.saveDefaultTheme() ? "THEME | Default colours saved for new instances." : "THEME | Unable to save default colours."; owner.repaint(); };
            load.onClick = [this] { finishHex(); owner.showThemeMenu(&load); };
            save.onClick = [this] { finishHex(); owner.saveShareFile(ShareKind::theme,0,false); };
            saveAs.onClick = [this] { finishHex(); owner.saveShareFile(ShareKind::theme,0,true); };
            close.onClick = [this] { owner.showTheme(false); };
            setMouseClickGrabsKeyboardFocus(false);
        }
        ~ThemeWindow() override
        {
            hexPreview.onEdit=nullptr; hexEditor.onTextChange=nullptr; hexEditor.onReturnKey=nullptr;
            hexEditor.onEscapeKey=nullptr; hexEditor.onFocusLost=nullptr;
            picker.removeChangeListener(this); roleList.setModel(nullptr);
        }
        void setZoomScale(float scale)
        {
            scale=juce::jlimit(.75f,3.f,scale);
            if(std::abs(scale-zoomScale)<.0001f) return;
            const auto centre=getBounds().getCentre(); zoomScale=scale;
            setSize(juce::roundToInt(590*scale),juce::roundToInt(420*scale));
            if(isVisible()) setTopLeftPosition(centre-juce::Point<int>(getWidth()/2,getHeight()/2));
            resized(); repaint();
        }
        void finishHex()
        {
            if(!hexEditor.isVisible()) return;
            // Valid complete values are already applied live. Incomplete input is discarded.
            hexEditor.setVisible(false);
            normaliseHex();
        }
        void refresh()
        {
            picker.setCurrentColour(juce::Colour(owner.palette[selected()]), juce::dontSendNotification);
            const auto previewColour=juce::Colour(owner.palette[selected()]);
            const auto ink=previewColour.contrasting();
            auto outline=colour(owner.palette,border);
            if(std::abs(outline.getPerceivedBrightness()-previewColour.getPerceivedBrightness())<.12f)
                outline=previewColour.interpolatedWith(ink,.25f);
            hexPreview.setOutline(outline);
            hexEditor.setColour(juce::TextEditor::backgroundColourId,previewColour);
            hexEditor.applyColourToAllText(ink);
            hexEditor.setColour(juce::TextEditor::outlineColourId,juce::Colours::transparentBlack);
            hexEditor.setColour(juce::TextEditor::focusedOutlineColourId,juce::Colours::transparentBlack);
            hexEditor.setColour(juce::TextEditor::highlightColourId,ink.withAlpha(.25f));
            hexEditor.setColour(juce::TextEditor::highlightedTextColourId,ink);
            hexEditor.setColour(juce::CaretComponent::caretColourId,ink);
            if(!hexEditor.isVisible()) normaliseHex();
            roleList.setColour(juce::ListBox::backgroundColourId, colour(owner.palette,inset));
            for(int row=0;row<getNumRows();++row) roleList.repaintRow(row);
            repaint(); picker.repaint();
            for(auto* button:{&resetOne,&resetAll,&saveDefault,&load,&save,&saveAs,&close}) button->repaint();
        }
        void paint(juce::Graphics& g) override
        {
            g.addTransform(juce::AffineTransform::scale(zoomScale));
            panelAt(g, {0,0,590,420}, owner.palette, panel, 6.0f);
            textAt(g, "THEME EDITOR", {12,4,220,25}, colour(owner.palette,value), 13,true,juce::Justification::centredLeft);
            textAt(g, "COMPONENTS", {12,34,224,15}, colour(owner.palette,text), 10,true,juce::Justification::centredLeft);
            panelAt(g,{246,30,340,386},owner.palette,panel,4.f);
            textAt(g, roles[selected()].title, {258,34,316,30}, colour(owner.palette,value), 13,true,juce::Justification::centredLeft);
        }
        void resized() override
        {
            scaledControls.setTransform(juce::AffineTransform());
            scaledControls.setBounds(0,0,590,420);
            scaledControls.setTransform(juce::AffineTransform::scale(zoomScale));
            roleList.setBounds(12,51,224,357); picker.setBounds(254,74,324,264);
            hexPreview.setBounds(258,78,316,30); hexEditor.setBounds(hexPreview.getLocalBounds());
            resetOne.setBounds(258,348,100,27); resetAll.setBounds(364,348,86,27); saveDefault.setBounds(456,348,118,27);
            load.setBounds(258,381,74,27); save.setBounds(338,381,74,27); saveAs.setBounds(418,381,76,27); close.setBounds(500,381,74,27);
        }
    private:
        void mouseMove(const juce::MouseEvent& e) override
        { setMouseCursor(static_cast<float>(e.getPosition().y)<30.f*zoomScale?juce::MouseCursor::DraggingHandCursor:juce::MouseCursor::NormalCursor); }
        void mouseEnter(const juce::MouseEvent& e) override { mouseMove(e); }
        void mouseExit(const juce::MouseEvent&) override
        { if(!moving) setMouseCursor(juce::MouseCursor::NormalCursor); }
        void mouseDown(const juce::MouseEvent& e) override
        {
            moving=e.mods.isLeftButtonDown() && static_cast<float>(e.getPosition().y)<30.f*zoomScale;
            if(moving) { dragOffset=e.getPosition(); toFront(false); }
        }
        void mouseDrag(const juce::MouseEvent& e) override
        {
            if(!moving) return;
            setTopLeftPosition(e.getScreenPosition()-dragOffset);
        }
        void mouseUp(const juce::MouseEvent& e) override { moving=false; mouseMove(e); }
        int getNumRows() override { return static_cast<int>(count); }
        void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selectedRow) override
        {
            if(row<0 || row>=static_cast<int>(count)) return;
            const auto i=static_cast<std::size_t>(row);
            if(selectedRow) { g.setColour(colour(owner.palette,accent).withAlpha(.20f)); g.fillRect(0,0,w,h); }
            const auto swatchY=(static_cast<float>(h)-16.f)*.5f;
            g.setColour(juce::Colour(owner.palette[i])); g.fillRoundedRectangle(5.f,swatchY,16.f,16.f,3.f);
            g.setColour(colour(owner.palette,border)); g.drawRoundedRectangle(5.f,swatchY,16.f,16.f,3.f,1.f);
            textAt(g,roles[i].title,{27,-1,w-31,h},colour(owner.palette,value),12.5f,true,juce::Justification::centredLeft);
        }
        void listBoxItemClicked(int row, const juce::MouseEvent& e) override
        {
            if (!e.mods.isPopupMenu() || !juce::isPositiveAndBelow(row, getNumRows())) return;
            const auto target = static_cast<std::size_t>(row);
            juce::PopupMenu menu;
            menu.setLookAndFeel(&owner.look);
            menu.addItem(1, "Copy");
            menu.addItem(2, "Paste", copiedColour.has_value());
            juce::Component::SafePointer<ThemeWindow> safe(this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&roleList).withTargetScreenArea(Rect(e.getScreenPosition().x,e.getScreenPosition().y,1,1)), [safe, target](int result) mutable
            {
                if (safe == nullptr || !safe->isVisible() || safe->owner.closing) return;
                if (result == 1)
                {
                    safe->copiedColour = safe->owner.processor.getInterface().colours[target];
                }
                else if (result == 2 && safe->copiedColour)
                {
                    safe->owner.processor.setColour(target, *safe->copiedColour);
                    safe->roleList.selectRow(static_cast<int>(target));
                    safe->owner.refresh();
                    safe->refresh();
                }
            });
        }
        void selectedRowsChanged(int) override { finishHex(); refresh(); }
        std::size_t selected() const { return static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(count)-1, roleList.getSelectedRow())); }
        void changeListenerCallback(juce::ChangeBroadcaster*) override
        {
            if (!isVisible()) return;
            owner.processor.setColour(selected(), picker.getCurrentColour().getARGB()); owner.refresh();
        }
        void beginHex()
        {
            if(owner.closing || !isVisible() || hexEditor.isVisible()) return;
            editingRole=selected(); normaliseHex(); hexEditor.setVisible(true);
            hexEditor.grabKeyboardFocus(); hexEditor.selectAll();
        }
        void normaliseHex()
        {
            if(owner.closing) return;
            hexEditor.setText(juce::Colour(owner.palette[selected()]).toDisplayString(false).toUpperCase(),false);
        }
        void applyHex()
        {
            if(owner.closing || !isVisible() || !hexEditor.isVisible() || editingRole!=selected()) return;
            const auto parsed=parseThemeHex(hexEditor.getText().trim().toStdString());
            if(!parsed || *parsed==owner.palette[selected()]) return;
            owner.processor.setColour(editingRole,*parsed); owner.refresh();
        }
        Canvas& owner;
        float zoomScale=1.f;
        juce::Component scaledControls;
        ThemeHexPreview hexPreview;
        juce::TextEditor hexEditor;
        std::size_t editingRole=0;
        juce::ListBox roleList;
        ThemeColourSelector picker;
        std::optional<std::uint32_t> copiedColour;
        juce::TextButton resetOne {"Reset colour"}, resetAll {"Reset all"}, saveDefault {"Set as Default"}, load {"Load"}, save {"Save"}, saveAs {"Save As"}, close {"Close"};
        bool moving=false;
        juce::Point<int> dragOffset;
    };
public:
    static constexpr int width = 926, height = 550;
    Canvas(SamplerAudioProcessor& p, std::function<void(int)> z)
        : processor(p), zoomCallback(std::move(z)), palette(p.getInterface().colours),
          logoButton(HeaderButton::logo,"GUI Zoom",palette), seqButton(HeaderButton::pages,"Open sequencers",palette),
          settingsButton(HeaderButton::settings,"Theme editor",palette), theme(*this), presetBrowser(*this)
    {
        // Editor-owned resources; no ImageCache/static GUI resources.
        logo = juce::ImageFileFormat::loadFrom(BinaryData::logo_png, BinaryData::logo_pngSize);
        // The optional background is reserved for the artwork stage. The
        // component-colour editor owns all panel backgrounds in this version.
        if (logo.isValid())
        {
            int left=logo.getWidth(), top=logo.getHeight(), right=-1, bottom=-1;
            for (int y=0; y<logo.getHeight(); ++y)
                for (int x=0; x<logo.getWidth(); ++x)
                    if (logo.getPixelAt(x,y).getAlpha() > 8)
                    { left=juce::jmin(left,x); top=juce::jmin(top,y); right=juce::jmax(right,x); bottom=juce::jmax(bottom,y); }
            if (right<left || bottom<top) logo=juce::Image();
            else
            {
                const float scale=juce::jmin(1.0f, 229.0f/logo.getWidth(), 43.0f/logo.getHeight());
                const float y0=5.0f+(43.0f-logo.getHeight()*scale)*.5f;
                logoHit=juce::Rectangle<float>(10+left*scale,y0+top*scale,(right-left+1)*scale,(bottom-top+1)*scale).getSmallestIntegerContainer();
            }
        }
        look.update(palette); zoomLook.update(palette); setLookAndFeel(&look);
        addAndMakeVisible(logoButton); addAndMakeVisible(seqButton); addAndMakeVisible(settingsButton);
        theme.setLookAndFeel(&look); theme.setSize(590,420); theme.setVisible(false);
        addChildComponent(presetBrowser); presetBrowser.setBounds(90,63,746,456);
        addChildComponent(numberEntry);
        numberEntry.setInputRestrictions(16,"0123456789.-");
        numberEntry.setJustification(juce::Justification::centred);
        numberEntry.onReturnKey=[this]{closeNumber(true);};
        numberEntry.onEscapeKey=[this]{closeNumber(false);};
        numberEntry.onFocusLost=[this]{closeNumber(false);};
        logoButton.onClick = [this] { openZoom(); };
        seqButton.onClick = [this] { processor.setPage(!processor.getInterface().sequencers); refresh(); };
        settingsButton.onClick = [this] { showTheme(!theme.isVisible()); };
        addMouseListener(&childHelp,true);
        refresh();
    }
    ~Canvas() override { closing=true; endMasterDrag(); processor.cancelMidiLearn(); if(overwriteWindow) { overwriteWindow->exitModalState(0); overwriteWindow->setLookAndFeel(nullptr); overwriteWindow.reset(); } numberEntry.onFocusLost=nullptr; numberEntry.onReturnKey=nullptr; numberEntry.onEscapeKey=nullptr; endBoundaryDrag(); endSequenceDrag(); chooser.reset(); removeMouseListener(&childHelp); juce::PopupMenu::dismissAllActiveMenus(); theme.setVisible(false); theme.setAlwaysOnTop(false); theme.removeFromDesktop(); theme.setLookAndFeel(nullptr); setLookAndFeel(nullptr); }
    void refresh()
    {
        auto s = processor.getInterface();
        const bool coloursChanged = palette != s.colours;
        const bool pageChanged = sequencers != s.sequencers;
        if (pageChanged) { endMasterDrag(); endBoundaryDrag(); endSequenceDrag(); closeNumber(false); }
        palette = s.colours; sequencers = s.sequencers;
        if (coloursChanged) { look.update(palette); zoomLook.update(palette); sendLookAndFeelChange(); if (theme.isVisible()) { theme.sendLookAndFeelChange(); theme.refresh(); } logoButton.repaint(); seqButton.repaint(); settingsButton.repaint(); presetBrowser.updateColours(); }
        seqButton.setToggleState(sequencers, juce::dontSendNotification);
        processor.collectSamples();
        const auto mv=masterParameter()->getValue();
        const auto revision=processor.midiRevision();
        bool audioChanged=mv!=lastMaster || revision!=lastMidiRevision;
        lastMaster=mv; lastMidiRevision=revision;
        for (int i=0;i<2;++i)
        {
            auto preview = processor.samplePreview(i);
            const float head = processor.samplePlayhead(i);
            const std::array<float,29> values {{paramValue(i,"root"),paramValue(i,"tune"),paramValue(i,"solo"),paramValue(i,"start"),paramValue(i,"end"),paramValue(i,"loop"),paramValue(i,"mode"),paramValue(i,"loopStart"),paramValue(i,"loopEnd"),paramValue(i,"xfade"),paramValue(i,"attack"),paramValue(i,"decay"),paramValue(i,"sustain"),paramValue(i,"release"),paramValue(i,"filter"),paramValue(i,"cutoff"),paramValue(i,"resonance"),paramValue(i,"pan"),paramValue(i,"volume"),paramValue(i,"cutoffRate"),paramValue(i,"cutoffAmount"),paramValue(i,"panRate"),paramValue(i,"panAmount"),paramValue(i,"cutoffInverted"),paramValue(i,"panInverted"),paramValue(i,"cutoffSync"),paramValue(i,"panSync"),paramValue(i,"cutoffDivision"),paramValue(i,"panDivision")}};
            audioChanged |= preview.revision != previews[i].revision || head != playheads[i] || values != pitchValues[i];
            const bool newSample=preview.revision != previews[i].revision;
            previews[i] = std::move(preview); playheads[i] = head; pitchValues[i] = values;
            if (newSample)
            {
                if (dragLayer==i || panLayer==i) endBoundaryDrag();
                if(numberLayer==i) closeNumber(false);
                views[i].reset(); refreshWave(i);
            }
        }
        for(int c=0;c<SamplerAudioProcessor::delayControlCount;++c) { const auto v=paramValue(2,controlID(2,c)); audioChanged|=v!=delayValues[c]; delayValues[c]=v; }
        const bool presetReset=processor.clearRestoredPresetAssociation();
        if(presetReset) presetBrowser.syncLoadedPreset();
        if (coloursChanged || pageChanged || sequencers || audioChanged || presetReset) repaint();
    }
    void setThemeZoom(float scale) { if(scale>0.f) theme.setZoomScale(scale); }
    void updateThemeStacking()
    {
        if (closing || !theme.isVisible()) return;
        const bool keepAbove = !chooser && !overwriteWindow && !themeMenuOpen;
        theme.setAlwaysOnTop(keepAbove);
        if (keepAbove) theme.toFront(false);
    }
    void showTheme(bool visible)
    {
        endMasterDrag(); endBoundaryDrag(); endSequenceDrag(); closeNumber(false);
        settingsButton.setToggleState(visible, juce::dontSendNotification);
        if (visible)
        {
            theme.setTopLeftPosition(getScreenBounds().getCentre()-juce::Point<int>(theme.getWidth()/2,theme.getHeight()/2));
            theme.addToDesktop(juce::ComponentPeer::windowHasDropShadow | juce::ComponentPeer::windowIsTemporary);
            theme.refresh(); theme.setVisible(true); updateThemeStacking(); theme.toFront(true);
        }
        else { theme.finishHex(); if(themeMenuOpen) juce::PopupMenu::dismissAllActiveMenus(); theme.setVisible(false); theme.setAlwaysOnTop(false); theme.removeFromDesktop(); }
        repaint();
    }
    void resized() override
    {
        // The version overlays the lower-right transparent area of the fitted logo.
        logoButton.setBounds(logoHit);
        seqButton.setBounds(281,12,28,28); settingsButton.setBounds(841,12,28,28);
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(colour(palette,background));
        if (logo.isValid()) g.drawImageWithin(logo,10,5,229,43,juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid | juce::RectanglePlacement::onlyReduceInSize);
        else textAt(g,juce::String(JucePlugin_Name).toUpperCase(),{10,5,229,43},colour(palette,value),20,true,juce::Justification::centredLeft);
        boxAt(g,{318,12,28,28},palette,"<");
        boxAt(g,{350,12,260,28},palette,processor.presetFile==juce::File{}?juce::String("INIT"):processor.presetFile.getFileNameWithoutExtension());
        boxAt(g,{614,12,28,28},palette,">");
        // Template list glyph, using the shared header mode styling.
        const Rect browserButton(653,12,28,28);
        modeButtonAt(g,browserButton,palette,accent,presetBrowser.isVisible());
        g.setColour(colour(palette,presetBrowser.isVisible()?accent:value));
        const auto iconBounds=browserButton.toFloat();
        const float left=iconBounds.getX()+iconBounds.getWidth()*.26f;
        for(int row=0;row<3;++row)
        {
            const float y=iconBounds.getY()+iconBounds.getHeight()*(.31f+static_cast<float>(row)*.19f);
            g.fillEllipse(left-1.25f,y-1.25f,2.5f,2.5f); g.drawLine(iconBounds.getX()+iconBounds.getWidth()*.43f,y,iconBounds.getRight()-iconBounds.getWidth()*.22f,y,1.5f);
        }
        modeButtonAt(g,{877,12,28,28},palette,accent,learnMode);
        templatefx::artwork::drawMidiLearnIcon(g,{877.0f,12.0f,28.0f,28.0f},colour(palette,learnMode?accent:value));
        textAt(g,"VOL",{726,14,34,24},colour(palette,text),10,true);
        g.setColour(colour(palette,track)); g.fillRoundedRectangle(762,25,57,3,1.5f);
        g.setColour(colour(palette,accent)); g.fillEllipse(masterThumbX()-4.5f,22,9,9);
        textAt(g,masterReadout(),{755,34,71,14},colour(palette,value),masterValueFontSize,true);
        textAt(g,juce::String("v")+JucePlugin_VersionString,{logoHit.getRight()-60,logoHit.getBottom()-12,60,12},colour(palette,text),10,false,juce::Justification::centredRight);
        g.setColour(colour(palette,accent)); g.fillRect(0,51,width,3);
        if (sequencers) { drawSequence(g, {8,63,910,225},0); drawSequence(g,{8,294,910,225},1); }
        else { drawLayerSurround(g,0); drawLayerSurround(g,1); drawSample(g,{8,63,452,368},0); drawSample(g,{466,63,452,368},1); drawLayerOutput(g,0); drawDelay(g); drawLayerOutput(g,1); }
        if(learnMode) drawMidiTargets(g);
        panelAt(g,{8,525,910,19},palette,inset,3);
        textAt(g,help,{15,525,875,19},colour(palette,text),helpFontSize,true,juce::Justification::centredLeft);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this) return;
        const auto point=e.getPosition();
        if(Rect(877,12,28,28).contains(point) && e.mods.isLeftButtonDown())
        {
            endMasterDrag(); endBoundaryDrag(); endSequenceDrag(); closeNumber(false);
            learnMode=!learnMode; processor.cancelMidiLearn();
            if(learnMode && presetBrowser.isVisible()) showPresets(false);
            help=learnMode?"MIDI LEARN | Click a control, then move a MIDI CC; right-click to clear.":"MIDI LEARN | Off.";
            repaint(); return;
        }
        if(learnMode)
        {
            visitMidiTargets(point,[&](const juce::String& id,Rect,bool,bool hit)
            {
                if(!hit) return;
                if(e.mods.isPopupMenu()) {processor.clearMidiLearn(id); help="MIDI LEARN | Mapping cleared.";}
                else if(e.mods.isLeftButtonDown()) {processor.armMidiLearn(id); help="MIDI LEARN | Move a MIDI CC to assign "+processor.parameters.getParameter(id)->getName(60)+".";}
            });
            repaint(); return;
        }
        if(masterHit(point))
        {
            auto* param=masterParameter();
            if(e.mods.isPopupMenu()) openNumber(3,0,false,{755,34,71,14});
            else if(e.mods.isMiddleButtonDown()) setSeqValue(param,param->convertFrom0to1(param->getDefaultValue()));
            else if(e.mods.isLeftButtonDown() && e.getNumberOfClicks()>1) setSeqValue(param,processor.savedMasterVolume());
            else if(e.mods.isLeftButtonDown()) {endMasterDrag(); masterDragging=true; masterDragX=point.x; masterDragOrigin=param->getValue(); param->beginChangeGesture(); if(Rect(762,23,57,7).contains(point) && !masterThumbHit(point)) { masterDragOrigin=std::clamp((point.x-762.f)/57.f,0.f,1.f); param->setValueNotifyingHost(masterDragOrigin); }}
            repaint(); return;
        }
        if(e.mods.isLeftButtonDown() && presetHeaderHit(e.getPosition()))
        {
            const auto pos=e.getPosition();
            if(Rect(318,12,28,28).contains(pos)) browsePreset(-1);
            else if(Rect(614,12,28,28).contains(pos)) browsePreset(1);
            else if(Rect(350,12,260,28).contains(pos)) showPresets(!presetBrowser.isVisible());
            else if(Rect(653,12,28,28).contains(pos)) showPresets(!presetBrowser.isVisible());
            return;
        }
        if(e.mods.isPopupMenu() && (Rect(350,12,260,28).contains(point) || Rect(653,12,28,28).contains(point))) {openPresetMenu(); return;}
        if(presetBrowser.isVisible()) {showPresets(false); return;}
        if (sequencers) { sequenceMouseDown(e); return; }
        const int index = controlGroupAt(e.getPosition());
        if (index < 0) return;
        const auto local = e.getPosition() - controlOrigin(index);
        const int phase=modSyncAt(index,local)>=0?modSyncAt(index,local):phaseAt(index,local);
        if(phase>=0)
        {
            if(e.mods.isLeftButtonDown())
            {
                const auto* id=controlID(index,phase);
                setParameter(index,id,paramValue(index,id)>.5f?0.f:1.f);
                repaint();
            }
            return;
        }
        const int control=controlAt(index,local);
        if (control>=0)
        {
            auto* p=layerParameter(index,control);
            if (e.mods.isPopupMenu())
            {
                if((index==2 && control==5) || (index<2 && control>=17)) openDivisionMenu(index,control);
                else openNumber(index,control,false,controlBounds(index,control));
            }
            else if(e.mods.isMiddleButtonDown()) setParameter(index,controlID(index,control),p->convertFrom0to1(p->getDefaultValue()));
            else if(e.mods.isLeftButtonDown())
            {
                if(e.getNumberOfClicks()>1) setParameter(index,controlID(index,control),processor.savedLayerControl(index,control));
                else {endBoundaryDrag(); dragLayer=index; dragControl=control; dragY=e.getPosition().y; dragOrigin=p->getValue(); p->beginChangeGesture();}
            }
            repaint(); return;
        }
        if(index==2)
        {
            if(e.mods.isLeftButtonDown())
            {
                const int toggle=delayToggleAt(local);
                if(toggle>=0) { const auto* id=controlID(2,toggle); setParameter(2,id,paramValue(2,id)>.5f?0.f:1.f); repaint(); }
            }
            return;
        }
        const int filterChoice=filterAt(index,local);
        if (filterChoice>0 && e.mods.isLeftButtonDown()) {setParameter(index,"filter",paramValue(index,"filter")==filterChoice?0.0f:static_cast<float>(filterChoice)); repaint(); return;}
        const int readout=boundaryReadout(index,local);
        if (readout>=0 && previews[index].loaded)
        {
            if (e.mods.isPopupMenu()) openNumber(index,readout,true,Rect(132+62*readout,259,62,15));
            else if (e.mods.isMiddleButtonDown()) changeBoundary(index,readout,(readout==1 || readout==3)?1.0:0.0,false,false);
            else if (e.mods.isLeftButtonDown())
            {
                if (e.getNumberOfClicks()>1) changeBoundary(index,readout,processor.savedBoundary(index,readout),false,false);
                else beginBoundaryDrag(index,readout,local.x);
            }
            repaint(); return;
        }
        if (Rect(8,35,436,186).contains(local) && previews[index].loaded)
        {
            if (e.mods.isPopupMenu()) { openWaveMenu(index); return; }
            if (e.mods.isMiddleButtonDown() || (e.mods.isLeftButtonDown() && e.getNumberOfClicks()>1))
            { views[index].reset(); refreshWave(index); repaint(); return; }
            if (!e.mods.isLeftButtonDown()) return;
            if (Rect(13,213,426,6).contains(local))
            {
                panLayer=index;
                views[index].pan((local.x-13)/426.0-views[index].left-views[index].span*.5);
                refreshWave(index); repaint(); return;
            }
            const int marker=markerAt(index,local);
            if (marker>=0) { beginBoundaryDrag(index,marker,local.x); dragFromWaveform=true; }
            return;
        }
        if (!e.mods.isLeftButtonDown()) return;
        if (Rect(105,7,48,21).contains(local)) openSample(index);
        else if (Rect(158,7,22,21).contains(local)) browseSample(index,-1);
        else if (Rect(184,7,22,21).contains(local)) browseSample(index,1);
        else if (Rect(237,7,59,21).contains(local)) setParameter(index,"loop",paramValue(index,"loop")>.5f?0.f:1.f);
        else if (Rect(302,7,67,21).contains(local)) openPlaybackMenu(index);
        else if (soloBounds().contains(local)) setParameter(index,"solo",paramValue(index,"solo")>.5f?0.f:1.f);
        else if (removeSampleBounds().contains(local) && canRemoveSample(index)) removeSample(index);
        else if (editHit(index,0,local)) openPitchMenu(index,true);
        else if (editHit(index,1,local)) openPitchMenu(index,false);
        else if (previews[index].loaded && visibleText({13,221,426,17},previews[index].name,filenameFontSize,true).contains(local))
            juce::File(previews[index].path).getParentDirectory().startAsProcess();
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if(masterDragging) {masterParameter()->setValueNotifyingHost(std::clamp(masterDragOrigin+(e.getPosition().x-masterDragX)/(e.mods.isShiftDown()?570.f:57.f),0.f,1.f)); repaint(); return;}
        if(learnMode) return;
        if (sequencers) { sequenceMouseDrag(e); return; }
        if (panLayer>=0)
        {
            auto& v=views[panLayer];
            const double x=(e.getPosition().x-(8+458*panLayer+13))/426.0;
            v.pan(x-v.left-v.span*.5); refreshWave(panLayer); repaint(); return;
        }
        if (dragLayer<0 || e.getDistanceFromDragStart()<1) return;
        if (dragMarker>=2 && dragMarker<=3 && !showLoop(dragLayer) && dragFromWaveform) { endBoundaryDrag(); return; }
        if (dragControl>=0)
        {
            auto* p=layerParameter(dragLayer,dragControl);
            const float delta=static_cast<float>(dragY-e.getPosition().y)/(e.mods.isShiftDown()?1200.f:150.f);
            p->setValueNotifyingHost(std::clamp(static_cast<float>(dragOrigin)+delta,0.f,1.f)); repaint(); return;
        }
        const int x=e.getPosition().x-(8+458*dragLayer);
        const double delta=dragMarker==4?(x-dragX)*.5:(x-dragX)*views[dragLayer].span/426.0;
        changeBoundary(dragLayer,dragMarker,dragOrigin+delta,snap[dragLayer] && !e.mods.isShiftDown(),true);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { endMasterDrag(); endBoundaryDrag(); endSequenceDrag(); }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (e.eventComponent!=this || dragLayer>=0 || panLayer>=0 || masterDragging || learnMode) return;
        if(masterHit(e.getPosition()) && std::abs(wheel.deltaY)>.0001f)
        {auto* param=masterParameter(); setSeqValue(param,std::clamp(actual(param)+(wheel.deltaY>0?1.f:-1.f)*(e.mods.isShiftDown()?.1f:1.f),-60.f,12.f)); repaint(); return;}
        if (sequencers) { sequenceWheel(e,wheel); return; }
        const int index=controlGroupAt(e.getPosition());
        if (index<0) return;
        const auto local=e.getPosition()-controlOrigin(index);
        const int control=controlAt(index,local);
        if(control>=0 && std::abs(wheel.deltaY)>.0001f)
        {
            auto* p=layerParameter(index,control);
            if((index==2 && control==5) || (index<2 && control>=17))
            {
                const auto now=juce::Time::getMillisecondCounter(); const int dir=wheel.deltaY>0?1:-1;
                const int field=index*20+control;
                if(field==divisionWheelField && dir==delayWheelDir && now-delayWheelTime<100u) return;
                divisionWheelField=field;
                delayWheelDir=dir; delayWheelTime=now;
                setParameter(index,controlID(index,control),std::clamp(paramValue(index,controlID(index,control))+static_cast<float>(dir),0.f,static_cast<float>(samplerSequence::rateCount-1))); repaint(); return;
            }
            const float norm=std::clamp(p->getValue()+(wheel.deltaY>0?1.f:-1.f)*(e.mods.isShiftDown()?.001f:.02f),0.f,1.f);
            setParameter(index,controlID(index,control),p->convertFrom0to1(norm)); repaint(); return;
        }
        if(index==2) return;
        if(std::abs(wheel.deltaY)>.0001f && (editHit(index,0,local) || editHit(index,1,local)))
        {
            const bool root=editHit(index,0,local); const char* id=root?"root":"tune";
            const auto now=juce::Time::getMillisecondCounter(); const int dir=wheel.deltaY>0?1:-1;
            const int field=index*2+(root?0:1);
            if(field==pitchWheelField && dir==pitchWheelDir && now-pitchWheelTime<100u) return;
            pitchWheelField=field; pitchWheelDir=dir; pitchWheelTime=now;
            setParameter(index,id,std::clamp(paramValue(index,id)+static_cast<float>(dir),root?0.f:-12.f,root?127.f:12.f)); repaint(); return;
        }
        if(!previews[index].loaded) return;
        const int marker=boundaryReadout(index,local);
        if (marker>=0 && std::abs(wheel.deltaY)>.0001f)
        {
            if (marker==4)
            { changeBoundary(index,4,paramValue(index,"xfade")+(wheel.deltaY>0?1.0:-1.0)*(e.mods.isShiftDown()?.1:1.0),false,false); repaint(); return; }
            const int frames=frameCount(index);
            const int current=markerFrame(index,marker);
            const int step=e.mods.isShiftDown()?1:std::max(1,static_cast<int>(std::round(frames*views[index].span/426.0)));
            changeBoundary(index,marker,static_cast<double>(current+(wheel.deltaY>0?step:-step))/frames,snap[index] && !e.mods.isShiftDown(),false);
            repaint(); return;
        }
        if (!Rect(8,35,436,186).contains(local)) return;
        auto& v=views[index];
        if (std::abs(wheel.deltaX)>std::abs(wheel.deltaY) || e.mods.isShiftDown())
        {
            const float delta=std::abs(wheel.deltaX)>std::abs(wheel.deltaY)?wheel.deltaX:wheel.deltaY;
            if (std::abs(delta)>.0001f) v.pan((delta>0?-1.0:1.0)*v.span*.12);
        }
        else if (std::abs(wheel.deltaY)>.0001f)
            v.zoom(wheel.deltaY>0?.8:1.25,(local.x-13)/426.0,frameCount(index));
        refreshWave(index); repaint();
    }
    bool isInterestedInFileDrag(const juce::StringArray& files) override
    { return !sequencers && files.size()==1 && SamplerAudioProcessor::supportedSample(juce::File(files[0])); }
    void filesDropped(const juce::StringArray& files, int x, int y) override
    {
        const int index = sampleAt({x,y});
        if (index >= 0 && isInterestedInFileDrag(files)
            && Rect(8+458*index+8,63+35,436,205).contains(x,y))
            loadSample(index,juce::File(files[0]));
    }
    void mouseMove(const juce::MouseEvent& e) override { updateHelp(e); updatePointer(e); }
    void mouseEnter(const juce::MouseEvent& e) override { updateHelp(e); updatePointer(e); }
private:
    friend class ThemeWindow;
    juce::RangedAudioParameter* masterParameter() const {return processor.parameters.getParameter(SamplerAudioProcessor::masterVolumeID);}
    juce::String masterReadout() const {return juce::String(actual(masterParameter()),1)+" dB";}
    float masterThumbX() const {return 762.f+57.f*masterParameter()->getValue();}
    bool masterThumbHit(juce::Point<int> pos) const {return juce::Point<float>(masterThumbX(),26.5f).getDistanceFrom(pos.toFloat())<=4.5f;}
    bool masterHit(juce::Point<int> pos) const {return Rect(762,25,57,3).contains(pos) || masterThumbHit(pos) || visibleText({726,14,34,24},"VOL",10,true).contains(pos) || visibleText({755,34,71,14},masterReadout(),masterValueFontSize,true).contains(pos);}
    void endMasterDrag() {if(masterDragging) masterParameter()->endChangeGesture(); masterDragging=false;}
    static int sampleAt(juce::Point<int> p)
    { return (Rect(8,63,452,368).contains(p) || Rect(8,431,290,88).contains(p)) ? 0 :
        (Rect(466,63,452,368).contains(p) || Rect(628,431,290,88).contains(p)) ? 1 : -1; }
    static bool presetHeaderHit(juce::Point<int> p) { return Rect(318,12,28,28).contains(p) || Rect(350,12,260,28).contains(p) || Rect(614,12,28,28).contains(p) || Rect(653,12,28,28).contains(p); }
    static Rect soloBounds() { return {375,7,39,21}; }
    static Rect removeSampleBounds() { return {420,7,21,21}; }
    bool canRemoveSample(int index) const
    { const auto& preview=previews[index]; return preview.loaded || preview.path.isNotEmpty() || preview.error.isNotEmpty(); }
    float paramValue(int index, const char* id) const
    { return processor.parameters.getRawParameterValue(SamplerAudioProcessor::parameterID(index,id))->load(); }
    void setParameter(int index, const char* id, float actual)
    {
        if (auto* parameter = processor.parameters.getParameter(SamplerAudioProcessor::parameterID(index,id)))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->convertTo0to1(actual));
            parameter->endChangeGesture();
        }
    }
    static int controlGroupAt(juce::Point<int> p) { return Rect(304,437,318,82).contains(p)?2:sampleAt(p); }
    static juce::Point<int> controlOrigin(int index) { return index>=2?juce::Point<int>(0,0):juce::Point<int>(8+458*index,63); }
    static const char* controlID(int index,int c) {return index==2?SamplerAudioProcessor::delayControlIDs[c]:SamplerAudioProcessor::layerControlIDs[c];}
    static const char* controlTitle(int index,int c)
    {
        static constexpr const char* layerNames[]={"A","D","S","R","","CUT","RES","PAN","VOL","RATE","AMT","RATE","AMT"};
        static constexpr const char* delayNames[]={"SEND 1","TIME","FDBK","MIX","SEND 2","TIME","DELAY","SYNC"};
        return index==2?delayNames[c]:c>=17?"RATE":layerNames[c];
    }
    void openDivisionMenu(int index,int control)
    {
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        const int current=static_cast<int>(paramValue(index,controlID(index,control)));
        for(int i=0;i<samplerSequence::rateCount;++i) menu.addItem(i+1,samplerSequence::rateNames[i],true,i==current);
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,index,control](int result) mutable
        { if(safe!=nullptr && !safe->closing && result>0) { safe->setParameter(index,controlID(index,control),static_cast<float>(result-1)); safe->repaint(); } });
    }
    static Rect syncLabel(int centreX,int centreY)
    {
        const int w=static_cast<int>(std::ceil(juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(10.f,juce::Font::bold)),"SYNC")));
        return {centreX-(w+12)/2+12,centreY-8,w,16};
    }
    static Rect syncLed(Rect label) {return {label.getX()-12,label.getCentreY()-4,8,8};}
    static Rect delaySyncLabel() {return syncLabel(401,446);}
    static Rect delayTitle() {return {433,440,60,13};}
    static Rect delayLed() {return {delayTitle().getCentreX()+24,442,8,8};}
    static Rect delayEnableHit() {return visibleText(delayTitle(),"DELAY",11,true).getUnion(delayLed());}
    static int delayToggleAt(juce::Point<int> p)
    {
        const auto label=delaySyncLabel();
        if(ledLabelHit(p,syncLed(label),label,"SYNC",10)) return 7;
        if(delayEnableHit().contains(p)) return 6;
        return -1;
    }
    juce::RangedAudioParameter* layerParameter(int index,int c) const {return processor.parameters.getParameter(SamplerAudioProcessor::parameterID(index,controlID(index,c)));}
    static Rect phaseBounds(int c) {return {c==13?235:427,283,14,14};}
    static int phaseAt(int index,juce::Point<int> p)
    {
        if(index!=0 && index!=1) return -1;
        for(int c=13;c<15;++c) if(phaseBounds(c).contains(p)) return c;
        return -1;
    }
    static Rect controlBounds(int index,int c)
    {
        if(index==2) return {309+(c==5?1:c)*62,454,60,59};
        if(c>=17) c=c==17?9:11;
        if(c>=9) return {235+(c-9)*52,298,49,60};
        if(c<4) return {13+c*53,298,49,60};
        const int x=index==0?0:162; // bottom filter origin relative to layer origin
        if(c==5) return {x+50,385,53,62};
        if(c==6) return {x+105,385,53,62};
        if(c==7) return {x+168,385,55,62};
        if(c==8) return {x+227,385,55,62};
        return {};
    }
    static Rect modSyncLed(int c)
    {
        const auto b=controlBounds(0,c==15?9:11);
        const auto label=visibleText(b.withHeight(14),"RATE",10.5f,true);
        return {label.getRight()+2,b.getY()+3,8,8};
    }
    static int modSyncAt(int index,juce::Point<int> p)
    {
        if(index<2) for(int c=15;c<=16;++c) if(modSyncLed(c).contains(p)) return c;
        return -1;
    }
    int activeLayerDial(int index,int c) const
    {
        if(c==9 && paramValue(index,"cutoffSync")>.5f) return 17;
        if(c==11 && paramValue(index,"panSync")>.5f) return 18;
        return c;
    }
    juce::String controlReadout(int index,int c) const
    {
        const float v=paramValue(index,controlID(index,c));
        juce::String readout;
        if(index==2)
        {
            if(c==5) return samplerSequence::rateNames[std::clamp(static_cast<int>(v),0,samplerSequence::rateCount-1)];
            if(c==1) return v>=1000?juce::String(v/1000,2)+" s":juce::String(v,0)+" ms";
            return juce::String(v,1)+"%";
        }
        if(c>=17) return samplerSequence::rateNames[std::clamp(static_cast<int>(v),0,samplerSequence::rateCount-1)];
        if(c==9 || c==11) return juce::String(v,2)+" Hz";
        if(c==0 || c==1 || c==3) readout=v>=1000?juce::String(v/1000,2)+" s":juce::String(v,v<10?1:0)+" ms";
        else if(c==5) readout=v>=1000?juce::String(v/1000,2)+" kHz":juce::String(v,0)+" Hz";
        else if(c==7) readout=std::abs(v)<.05f?juce::String("C"):juce::String(std::abs(v),0)+(v<0?"% L":"% R");
        else if(c==8) readout=juce::String(v,1)+" dB";
        else readout=juce::String(v,1)+"%";
        return readout;
    }
    int controlAt(int index,juce::Point<int> p) const
    {
        if(index==2)
        {
            for(int i=0;i<5;++i) { const int c=i==1 && paramValue(2,"sync")>.5f?5:i; if(dialHit(controlBounds(index,c),p,controlTitle(index,c),controlReadout(index,c))) return c; }
            return -1;
        }
        if(modSyncAt(index,p)>=0) return -1;
        for(int j=0;j<SamplerAudioProcessor::layerDialControlCount;++j)
        {
            const int c=activeLayerDial(index,j);
            if(c!=4 && dialHit(controlBounds(index,c),p,controlTitle(index,c),controlReadout(index,c))) return c;
        }
        return -1;
    }
    static Rect filterBounds(int index,int c) {return {(index==0?0:162)+9,388+(c-1)*18,42,17};}
    static int filterAt(int index,juce::Point<int> p)
    {
        const char* names[]={"LP","HP","BP"};
        for(int c=1;c<=3;++c)
        {
            const auto cell=filterBounds(index,c);
            if(ledLabelHit(p,{cell.getX()+4,cell.getCentreY()-5,10,10},cell.withTrimmedLeft(20),names[c-1],9)) return c;
        }
        return 0;
    }
    static const char* controlHelp(int index,int c)
    {
        const char* names[]={"ATTACK | Time for each note to reach full amplitude.","DECAY | Time to fall from peak to sustain level.","SUSTAIN | Held-note amplitude after decay.","RELEASE | Time to fade after note-off.","FILTER | Resonant low-, high- or band-pass filtering.","CUTOFF | Frequency of the layer's resonant filter.","RESONANCE | Emphasis around the filter cutoff.","PAN | Stereo balance of this sample layer.","VOLUME | Output gain of this sample layer.","CUTOFF LFO RATE | Speed of filter modulation.","CUTOFF LFO AMOUNT | Filter modulation depth, up to four octaves.","PAN LFO RATE | Speed of stereo balance modulation.","PAN LFO AMOUNT | Depth of stereo balance modulation."};
        const char* delayHelp[]={"SEND 1 | Amount of Sample 1 sent to delay.","DELAY TIME | Free delay time in milliseconds.","FEEDBACK | Amount of delay returned to its input.","MIX | Level of the shared wet delay return.","SEND 2 | Amount of Sample 2 sent to delay.","DELAY TIME | Host-synced note division.","DELAY | Enable the shared stereo delay.","SYNC | Switch between host-synced and free delay time."}; return index==2?delayHelp[c]:c==17?"CUTOFF LFO RATE | Host-synced note division.":c==18?"PAN LFO RATE | Host-synced note division.":names[c];
    }
    void openNumber(int index,int control,bool boundary,Rect bounds)
    {
        endBoundaryDrag(); closeNumber(false);
        numberLayer=index; numberControl=control; numberBoundary=boundary;
        const auto txt=index==3?juce::String(actual(masterParameter()),1):boundary?(control==4?juce::String(paramValue(index,"xfade"),1):juce::String(markerFrame(index,control))):juce::String(paramValue(index,controlID(index,control)),1);
        numberEntry.setColour(juce::TextEditor::backgroundColourId,colour(palette,inset));
        numberEntry.setColour(juce::TextEditor::textColourId,colour(palette,value));
        numberEntry.setColour(juce::TextEditor::outlineColourId,colour(palette,accent));
        auto pos=bounds.withHeight(23).withWidth(std::max(78,bounds.getWidth())).translated(controlOrigin(index).x,controlOrigin(index).y);
        pos.setX(std::min(pos.getX(),getWidth()-pos.getWidth()-8));
        pos.setY(std::min(pos.getY(),getHeight()-pos.getHeight()-8));
        numberEntry.setBounds(pos); numberEntry.setText(txt,false); numberEntry.setVisible(true); numberEntry.toFront(true); numberEntry.grabKeyboardFocus(); numberEntry.selectAll();
    }
    void closeNumber(bool commit)
    {
        if(numberLayer<0) return;
        const int index=numberLayer,c=numberControl; const bool boundary=numberBoundary;
        const auto txt=numberEntry.getText().trim(); numberLayer=-1; numberEntry.setVisible(false);
        if(commit && txt.isNotEmpty() && txt.containsAnyOf("0123456789"))
        {
            const double v=txt.getDoubleValue();
            if(index==3) setSeqValue(masterParameter(),std::clamp(static_cast<float>(v),-60.f,12.f));
            else if(boundary && frameCount(index)>0) changeBoundary(index,c,c==4?v:v/frameCount(index),false,false);
            else if(!boundary) {auto* p=layerParameter(index,c); auto range=p->getNormalisableRange(); setParameter(index,controlID(index,c),std::clamp(static_cast<float>(v),range.start,range.end));}
        }
        repaint();
    }
    int frameCount(int index) const { return previews[index].audio ? previews[index].audio->getNumSamples():0; }
    samplerAudio::Region region(int index) const
    { return samplerAudio::playbackRegion(frameCount(index),paramValue(index,"start"),paramValue(index,"end")); }
    samplerAudio::Region loopRegion(int index) const
    { return samplerAudio::loopRegion(region(index),frameCount(index),paramValue(index,"loopStart"),paramValue(index,"loopEnd")); }
    bool showLoop(int index) const { return paramValue(index,"loop")>.5f; }
    static const char* markerID(int marker)
    { static const char* ids[]={"start","end","loopStart","loopEnd","xfade"}; return ids[marker]; }
    int markerFrame(int index,int marker) const
    { const auto r=marker>=2?loopRegion(index):region(index); return (marker&1)?r.end:r.start; }
    static const char* editName(int field)
    { static const char* names[]={"ROOT","TUNE","START","END","L.START","L.END","XFADE"}; return names[field]; }
    juce::String editValue(int index,int field) const
    {
        if(field==0) return noteName(static_cast<int>(paramValue(index,"root")));
        if(field==1) return juce::String(static_cast<int>(paramValue(index,"tune")))+" st";
        if(field==6) return juce::String(paramValue(index,"xfade"),1)+" ms";
        return juce::String(markerFrame(index,field-2));
    }
    bool editHit(int index,int field,juce::Point<int> p) const
    {
        const int x=8+62*field;
        return visibleText({x,243,62,15},editName(field),10,true).contains(p)
            || visibleText({x,259,62,15},editValue(index,field),valueFontSize,true).contains(p);
    }
    int boundaryReadout(int index,juce::Point<int> p) const
    {
        for(int i=0;i<5;++i) if(editHit(index,i+2,p)) return i;
        return -1;
    }
    static juce::Path markerHandle(int marker,float x,float y)
    {
        juce::Path path;
        if(marker<2)
        {
            const float my=y+(marker?210.f:41.f);
            path.startNewSubPath(x,my); path.lineTo(x+(marker?-7.f:7.f),my); path.lineTo(x,my+(marker?-8.f:8.f));
        }
        else
        {
            const float my=y+(marker==2?83.f:168.f);
            path.startNewSubPath(x,my-5.f); path.lineTo(x+(marker==2?7.f:-7.f),my); path.lineTo(x,my+5.f);
        }
        path.closeSubPath(); return path;
    }
    int markerAt(int index,juce::Point<int> p) const
    {
        if (!Rect(8,35,436,178).contains(p) || frameCount(index)<=0) return -1;
        const int frames=frameCount(index), count=showLoop(index)?4:2;
        const int preferred=p.y<61?0:p.y<121?2:p.y<182?3:1;
        int best=-1; double score=10000.;
        for(int m=0;m<count;++m)
        {
            const double x=views[index].x(static_cast<double>(markerFrame(index,m))/frames);
            if(x<0.0 || x>1.0) continue;
            const float mx=static_cast<float>(13+426*x);
            // Handles take precedence over coincident lines; no invisible horizontal padding.
            if(markerHandle(m,mx,0.f).contains(p.toFloat().x,p.toFloat().y)) return m;
            const float distance=std::abs(static_cast<float>(p.x)-mx);
            const bool line=m<2 ? p.y>=41 && p.y<=210 && distance<=.75f : p.y>=49 && p.y<=202 && distance<=1.5f;
            if(!line) continue;
            const double rank=distance+(m==preferred?-8.:0.);
            if(rank<score) {score=rank;best=m;}
        }
        return best;
    }
    void beginBoundaryDrag(int layer,int marker,int x)
    {
        endBoundaryDrag();
        dragLayer=layer; dragMarker=marker; dragX=x;
        dragOrigin=marker==4?paramValue(layer,"xfade"):static_cast<double>(markerFrame(layer,marker))/frameCount(layer);
        if (auto* p=processor.parameters.getParameter(SamplerAudioProcessor::parameterID(layer,markerID(marker)))) p->beginChangeGesture();
    }
    void endBoundaryDrag()
    {
        if (dragLayer>=0)
        {
            if(dragControl>=0) layerParameter(dragLayer,dragControl)->endChangeGesture();
            else if(dragMarker>=0) if (auto* p=processor.parameters.getParameter(SamplerAudioProcessor::parameterID(dragLayer,markerID(dragMarker)))) p->endChangeGesture();
        }
        dragLayer=dragMarker=panLayer=dragControl=-1; dragFromWaveform=false;
    }
    void changeBoundary(int index,int marker,double position,bool snapping,bool dragging)
    {
        const int frames=frameCount(index); if (frames<=0) return;
        float actual=0.f;
        if(marker==4) actual=static_cast<float>(std::clamp(position,0.0,100.0));
        else
        {
            const auto r=region(index), loop=loopRegion(index);
            const int low=marker==0?0:marker==1?r.start+1:marker==2?r.start:loop.start+1;
            const int high=marker==0?r.end-1:marker==1?frames:marker==2?loop.end-1:r.end;
            int frame=std::clamp(static_cast<int>(std::round(std::clamp(position,0.0,1.0)*frames)),low,high);
            if (snapping)
            {
                const auto& preview=previews[index];
                const int radius=static_cast<int>(std::clamp(preview.rate*.005,1.0,2048.0));
                frame=samplerAudio::snapBoundary(preview.audio->getReadPointer(0),frames,frame,low,high,radius);
            }
            actual=static_cast<float>(static_cast<double>(frame)/frames);
        }
        if (dragging)
        {
            if (auto* p=processor.parameters.getParameter(SamplerAudioProcessor::parameterID(index,markerID(marker))))
                p->setValueNotifyingHost(p->convertTo0to1(actual));
        }
        else setParameter(index,markerID(marker),actual);
    }
    void openPlaybackMenu(int index)
    {
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        const char* names[]={"Forward","Bounce","Reverse"};
        for(int i=0;i<3;++i) menu.addItem(i+1,names[i],true,static_cast<int>(paramValue(index,"mode"))==i);
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,index](int result) mutable
        { if(safe!=nullptr && result>=1 && result<=3) { safe->setParameter(index,"mode",static_cast<float>(result-1)); safe->repaint(); } });
    }
    void openWaveMenu(int index)
    {
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        menu.addItem(1,"Snap to zero crossings",true,snap[index]);
        menu.addItem(2,"Fit selected region"); menu.addItem(3,"Reset waveform zoom");
        juce::Component::SafePointer<Canvas> safe(this);
        const auto revision=previews[index].revision;
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,index,revision](int id) mutable
        {
            if (safe==nullptr || !id || safe->previews[index].revision!=revision || !safe->previews[index].loaded) return;
            auto& v=safe->views[index];
            if (id==1) safe->snap[index]=!safe->snap[index];
            else if (id==2)
            {
                const auto r=safe->region(index); const auto frames=safe->frameCount(index);
                const double a=static_cast<double>(r.start)/frames, b=static_cast<double>(r.end)/frames;
                v.reset(); v.zoom(b-a,.5,frames); v.pan((a+b)*.5-v.left-v.span*.5);
            }
            else if (id==3) v.reset();
            safe->refreshWave(index); safe->repaint();
        });
    }
    void refreshWave(int index)
    {
        const auto& preview=previews[index];
        auto& result=waveColumns[index];
        if (!preview.audio || !preview.peaks) { result={}; return; }
        const int frames=frameCount(index), bins=static_cast<int>(preview.peaks->size());
        const auto& view=views[index];
        for (int px=0;px<426;++px)
        {
            const int first=std::clamp(static_cast<int>(std::floor(view.at(px/426.0)*frames)),0,frames-1);
            const int end=std::clamp(static_cast<int>(std::ceil(view.at((px+1)/426.0)*frames)),first+1,frames);
            float lo=1.0f, hi=-1.0f;
            if (static_cast<double>(end-first)*bins/frames<2.0)
            {
                // At high zoom use real samples, not enlarged overview bins.
                for (int c=0;c<preview.audio->getNumChannels();++c)
                {
                    const auto range=preview.audio->findMinMax(c,first,end-first);
                    lo=std::min(lo,range.getStart()); hi=std::max(hi,range.getEnd());
                }
            }
            else
            {
                const int a=static_cast<int>((static_cast<juce::int64>(first+1)*bins-1)/frames);
                const int b=std::min(bins-1,static_cast<int>((static_cast<juce::int64>(end)*bins-1)/frames));
                for (int k=a;k<=b;++k)
                {
                    const auto range=(*preview.peaks)[static_cast<std::size_t>(k)];
                    lo=std::min(lo,range.getStart()); hi=std::max(hi,range.getEnd());
                }
            }
            result[static_cast<std::size_t>(px)]={std::clamp(lo,-1.0f,1.0f),std::clamp(hi,-1.0f,1.0f)};
        }
    }
    void loadSample(int index, const juce::File& file)
    {
        const auto error = processor.loadSample(index,file);
        help = error.isEmpty() ? "SAMPLE | Loaded " + file.getFileName() : "SAMPLE | " + error;
        refresh(); repaint();
    }
    void removeSample(int index)
    {
        endBoundaryDrag(); closeNumber(false);
        processor.clearSample(index);
        setParameter(index,"solo",0.f);
        help="REMOVE SAMPLE | Sample "+juce::String(index+1)+" removed.";
        refresh(); repaint();
    }
    void openSample(int index)
    {
        if (closing || chooser || overwriteWindow) return;
        auto folder = juce::File::isAbsolutePath(previews[index].path) ? juce::File(previews[index].path).getParentDirectory()
            : juce::File::getSpecialLocation(juce::File::userMusicDirectory);
        chooser = std::make_unique<juce::FileChooser>("Load sample " + juce::String(index+1), folder, SamplerAudioProcessor::sampleWildcard());
        updateThemeStacking();
        juce::Component::SafePointer<Canvas> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe,index](const juce::FileChooser& fc) mutable
            {
                const auto file = fc.getResult();
                // Defer loading and destruction until the chooser's callback returns.
                juce::MessageManager::callAsync([safe,index,file]() mutable
                {
                    if (safe == nullptr || safe->closing) return;
                    safe->chooser.reset();
                    if (file.existsAsFile()) safe->loadSample(index,file);
                    safe->updateThemeStacking();
                });
            });
    }
    void browseSample(int index,int direction)
    {
        if (!juce::File::isAbsolutePath(previews[index].path)) { openSample(index); return; }
        const juce::File current(previews[index].path);
        juce::Array<juce::File> files;
        current.getParentDirectory().findChildFiles(files,juce::File::findFiles,false,"*");
        for (int i=files.size();--i>=0;) if (!SamplerAudioProcessor::supportedSample(files[i])) files.remove(i);
        // Natural filename ordering, same folder only.
        struct Compare { int compareElements(const juce::File& a,const juce::File& b) const { return a.getFileName().compareNatural(b.getFileName()); } } compare;
        files.sort(compare);
        if (files.isEmpty()) { help="SAMPLE | No supported audio files in this folder."; return; }
        const int at = files.indexOf(current);
        const int next = at<0 ? (direction>0?0:files.size()-1) : (at+direction+files.size())%files.size();
        if (next!=at) loadSample(index,files[next]);
    }
    static juce::String noteName(int note) { return juce::MidiMessage::getMidiNoteName(note,true,true,3); }
    void openPitchMenu(int index,bool root)
    {
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        const int current = static_cast<int>(paramValue(index,root?"root":"tune"));
        if (root)
        {
            menu.addSectionHeader("Root note");
            for (int octave=0;octave<11;++octave)
            {
                juce::PopupMenu group; group.setLookAndFeel(&look);
                for(int note=octave*12;note<juce::jmin(128,(octave+1)*12);++note)
                    group.addItem(note+1,noteName(note),true,note==current);
                menu.addSubMenu("Octave " + juce::String(octave-2),group);
            }
        }
        else
        {
            menu.addSectionHeader("Tune (semitones)");
            for(int st=-12;st<=12;++st) menu.addItem(st+13,juce::String(st)+" st",true,st==current);
        }
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,index,root](int result) mutable
        { if (safe!=nullptr && result>0) { safe->setParameter(index,root?"root":"tune",static_cast<float>(result-(root?1:13))); safe->repaint(); } });
    }
    void updatePointer(const juce::MouseEvent& e)
    {
        auto shape=juce::MouseCursor::NormalCursor;
        if (e.eventComponent==this && !sequencers)
        {
            const int i=controlGroupAt(e.getPosition());
            if (i>=0)
            {
                const auto local=e.getPosition()-controlOrigin(i);
                if(controlAt(i,local)>=0) shape=juce::MouseCursor::UpDownResizeCursor;
                else if(i==2) { if(delayToggleAt(local)>=0) shape=juce::MouseCursor::PointingHandCursor; }
                else if (modSyncAt(i,local)>=0 || phaseAt(i,local)>=0 || filterAt(i,local)>0 || editHit(i,0,local) || editHit(i,1,local)
                         || Rect(105,7,48,21).contains(local) || Rect(158,7,22,21).contains(local)
                         || Rect(184,7,22,21).contains(local) || Rect(237,7,59,21).contains(local)
                         || Rect(302,7,67,21).contains(local) || soloBounds().contains(local)
                         || (removeSampleBounds().contains(local) && canRemoveSample(i))
                         || (previews[i].loaded && visibleText({13,221,426,17},previews[i].name,filenameFontSize,true).contains(local)))
                    shape=juce::MouseCursor::PointingHandCursor;
                else if (previews[i].loaded && (boundaryReadout(i,local)>=0 || markerAt(i,local)>=0)) shape=juce::MouseCursor::LeftRightResizeCursor;
                else if (previews[i].loaded && Rect(13,213,426,6).contains(local)) shape=juce::MouseCursor::DraggingHandCursor;
            }
        }
        if(e.eventComponent==this && sequencers)
        {
            const int layer=sequenceAt(e.getPosition());
            if(layer>=0)
            {
                const auto pos=sequenceLocal(layer,e.getPosition());
                int step=-1,lane=-1;
                if(seqLengthHit(layer,pos)) shape=juce::MouseCursor::LeftRightResizeCursor;
                else if(seqRateHit(layer,pos)) shape=juce::MouseCursor::UpDownResizeCursor;
                else if(seqHit(pos,step,lane)) shape=lane<2?juce::MouseCursor::UpDownResizeCursor:juce::MouseCursor::PointingHandCursor;
                else if(seqOnHit(layer,pos) || seqSyncHit(pos) || seqActionAt(pos)>=0 || Rect(21,seqY+177,89,24).contains(pos)) shape=juce::MouseCursor::PointingHandCursor;
            }
        }
        if(e.eventComponent==this)
        {
            if(learnMode) {shape=juce::MouseCursor::NormalCursor; visitMidiTargets(e.getPosition(),[&](const juce::String&,Rect,bool,bool hit){if(hit) shape=juce::MouseCursor::PointingHandCursor;});}
            else if(masterHit(e.getPosition())) shape=juce::MouseCursor::LeftRightResizeCursor;
            if(Rect(877,12,28,28).contains(e.getPosition())) shape=juce::MouseCursor::PointingHandCursor;
        }
        if(e.eventComponent==this && (Rect(318,12,28,28).contains(e.getPosition()) || Rect(350,12,260,28).contains(e.getPosition()) || Rect(614,12,28,28).contains(e.getPosition()) || Rect(653,12,28,28).contains(e.getPosition()))) shape=juce::MouseCursor::PointingHandCursor;
        setMouseCursor(juce::MouseCursor(shape));
    }
    void updateHelp(const juce::MouseEvent& e)
    {
        juce::String next = sequencers ? "SEQUENCERS | Hold a MIDI key to play either enabled sequence." : "SAMPLE | Load a sample into either player, then play MIDI notes.";
        auto* c = e.eventComponent;
        if(c==&numberEntry && numberLayer>=0) next=numberLayer==3?"MASTER VOLUME | Enter output gain in dB.":numberBoundary?"POSITION | Enter the sample position or crossfade time; Enter confirms, Escape cancels.":controlHelp(numberLayer,numberControl);
        else if (c==&logoButton) next="GUI ZOOM | Change the interface size.";
        else if (c==&seqButton) next="SEQUENCERS | Switch between the sample players and both sequencers.";
        else if (c==&settingsButton || c==&theme || (c != nullptr && theme.isParentOf(c))) next="THEME | Select a component colour and customise the interface.";
        else if(c==&presetBrowser || (c!=nullptr && presetBrowser.isParentOf(c))) next="PRESET BROWSER | Select a folder, audition a preset or manage Favourites.";
        else if(c==this && presetHeaderHit(e.getPosition())) next="PRESET | Browse sounds; right-click the name or list icon for the preset menu.";
        else if(c==this && Rect(877,12,28,28).contains(e.getPosition())) next="MIDI LEARN | Assign MIDI CC controllers to visible parameters.";
        else if(c==this && masterHit(e.getPosition())) next="MASTER VOLUME | Final stereo output gain, including delay.";
        else if(c==this && learnMode) {next="MIDI LEARN | Click a control to assign; right-click to clear."; visitMidiTargets(e.getPosition(),[&](const juce::String& id,Rect,bool,bool hit){if(hit) next="MIDI LEARN | "+processor.parameters.getParameter(id)->getName(60)+"; click to arm, right-click to clear.";});}
        else if (c==this && sequencers) next=sequenceHelp(e.getPosition());
        else if (c == this && !sequencers)
        {
            const auto position = e.getEventRelativeTo(this).getPosition();
            const int index = sampleAt(position);
            if (Rect(304,437,318,82).contains(position))
            {
                const int dc=controlAt(2,position), toggle=delayToggleAt(position);
                next=dc>=0?controlHelp(2,dc):toggle>=0?controlHelp(2,toggle):"DELAY | Shared stereo send delay.";
            }
            if (index >= 0)
            {
                const auto local = position - juce::Point<int>(8+458*index,63);
                if (Rect(105,7,48,21).contains(local)) next="LOAD | Choose an audio file for this sample player.";
                else if (Rect(158,7,22,21).contains(local)) next="PREVIOUS SAMPLE | Load the previous audio file in the same folder.";
                else if (Rect(184,7,22,21).contains(local)) next="NEXT SAMPLE | Load the next audio file in the same folder.";
                else if (Rect(237,7,59,21).contains(local)) next="LOOP | Repeat the selected loop region while the note is held.";
                else if (Rect(302,7,67,21).contains(local)) next="PLAYBACK | Forward, Bounce or Reverse playback direction.";
                else if (soloBounds().contains(local)) next="SOLO | Hear only this loaded player, or both if both are soloed.";
                else if (removeSampleBounds().contains(local)) next="REMOVE SAMPLE | Unload this sample without deleting its audio file.";
                else if (editHit(index,0,local)) next="ROOT NOTE | MIDI note that plays at the original sample pitch.";
                else if (editHit(index,1,local)) next="TUNE | Transpose this player by up to twelve semitones.";
                else if(modSyncAt(index,local)>=0) next=modSyncAt(index,local)==15?"CUTOFF LFO SYNC | Switch between Hz and host tempo.":"PAN LFO SYNC | Switch between Hz and host tempo.";
                else if(phaseAt(index,local)>=0) next=phaseAt(index,local)==13?"CUTOFF LFO PHASE | Switch between normal and inverted filter modulation.":"PAN LFO PHASE | Switch between normal and inverted stereo modulation.";
                else if(controlAt(index,local)>=0) next=controlHelp(index,controlAt(index,local));
                else if(filterAt(index,local)>0) next="FILTER | Select low-, high- or band-pass; select the active type again to bypass.";
                else if (boundaryReadout(index,local)==0) next="START | First source sample; drag, wheel or right-click to enter a position.";
                else if (boundaryReadout(index,local)==1) next="END | Exclusive source-sample boundary; drag, wheel or enter a position.";
                else if (boundaryReadout(index,local)==2) next="LOOP START | First source sample in the loop; drag, wheel or enter a position.";
                else if (boundaryReadout(index,local)==3) next="LOOP END | Exclusive loop boundary in source samples; drag, wheel or enter a position.";
                else if (boundaryReadout(index,local)==4) next="XFADE | Smooth forward/reverse loop wraps, up to 100 ms.";
                else if (previews[index].loaded && visibleText({13,221,426,17},previews[index].name,filenameFontSize,true).contains(local)) next="SAMPLE FILE | Click the filename to open its containing folder.";
                else if (Rect(8,35,436,186).contains(local)) next=!previews[index].loaded?"WAVEFORM | Load or drop a sample to display its waveform.":Rect(13,213,426,6).contains(local)?"WAVEFORM VIEW | Drag the overview to scroll the zoomed waveform.":"WAVEFORM | ADSR preview at root pitch; drag markers, wheel zooms, Shift-wheel scrolls.";
                else next="SAMPLE | Independent pitched playback, amplitude envelope, filter and modulation.";
            }
        }
        if (next != help) { help=next; repaint(8,525,910,19); }
    }
    void openZoom()
    {
        if(closing || chooser || overwriteWindow || themeMenuOpen) return;
        if(zoomMenuOpen) { juce::PopupMenu::dismissAllActiveMenus(); return; }
        zoomMenuOpen=true;
        juce::PopupMenu menu; menu.setLookAndFeel(&zoomLook);
        const auto current=processor.getInterface().zoom;
        menu.addSectionHeader("GUI Zoom: "+juce::String(current)+"%");
        for(int z=75;z<=300;z+=25) menu.addItem(z,juce::String(z)+"%",true,z==current);
        menu.addSeparator(); menu.addItem(301,"Set as Default");
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&logoButton)
            .withTargetScreenArea(logoButton.getScreenBounds())
            .withPreferredPopupDirection(juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(75).withMaximumNumColumns(1).withStandardItemHeight(19),
            [safe](int id) mutable
            {
                if(safe==nullptr || safe->closing) return;
                safe->zoomMenuOpen=false;
                if(id==301) { safe->help=safe->processor.saveDefaultZoom()?"GUI ZOOM | Default size saved.":"GUI ZOOM | Unable to save default size."; safe->repaint(); }
                else if(id>=75 && id<=300) safe->zoomCallback(id);
            });
    }
    void drawLayerSurround(juce::Graphics& g,int index)
    {
        // The two outer panels wrap around the independent shared delay.
        juce::Path outline;
        if(index==0)
        {
            outline.startNewSubPath(8.5f,63.5f); outline.lineTo(459.5f,63.5f); outline.lineTo(459.5f,430.5f);
            outline.lineTo(297.5f,430.5f); outline.lineTo(297.5f,518.5f); outline.lineTo(8.5f,518.5f);
        }
        else
        {
            outline.startNewSubPath(466.5f,63.5f); outline.lineTo(917.5f,63.5f); outline.lineTo(917.5f,518.5f);
            outline.lineTo(628.5f,518.5f); outline.lineTo(628.5f,430.5f); outline.lineTo(466.5f,430.5f);
        }
        outline.closeSubPath(); const auto path=outline.createPathWithRoundedCorners(5.f);
        g.setColour(colour(palette,panel)); g.fillPath(path);
        g.setColour(colour(palette,index==0?layer1:layer2).withAlpha(.65f)); g.strokePath(path,juce::PathStrokeType(1.f));
    }
    void drawSample(juce::Graphics& g, Rect b, int index)
    {
        auto role=index==0?layer1:layer2;
        const auto loopRole=index==0?loopMarker1:loopMarker2;
        const int x=b.getX(),y=b.getY();
        textAt(g,"SAMPLE "+juce::String(index+1),{x+10,y+7,95,20},colour(palette,role),13,true,juce::Justification::centredLeft);
        const char* directions[]={"FWD","BOUNCE","REV"};
        const char* names[]={"LOAD","<",">","LOOP",directions[std::clamp(static_cast<int>(paramValue(index,"mode")),0,2)]};
        const int offsets[]={105,158,184,237,302}; const int widths[]={48,22,22,59,67};
        for(int i=0;i<5;++i)
        {
            const Rect button(x+offsets[i],y+7,widths[i],21);
            if(i==3)
            {
                modeButtonAt(g,button,palette,loopRole,paramValue(index,"loop")>.5f);
                textAt(g,names[i],button.reduced(2),colour(palette,value),10.f,true);
            }
            else boxAt(g,button,palette,names[i],value);
        }
        const auto solo=soloBounds().translated(x,y);
        modeButtonAt(g,solo,palette,active,paramValue(index,"solo")>.5f);
        textAt(g,"SOLO",solo.reduced(2),colour(palette,value),10.f,true);
        const auto remove=removeSampleBounds().translated(x,y);
        panelAt(g,remove,palette,inset,3.f);
        g.setColour(colour(palette,value).withMultipliedAlpha(canRemoveSample(index)?1.f:.35f));
        const auto centre=remove.toFloat().getCentre();
        g.drawLine(centre.x-4.f,centre.y-4.f,centre.x+4.f,centre.y+4.f,1.4f);
        g.drawLine(centre.x-4.f,centre.y+4.f,centre.x+4.f,centre.y-4.f,1.4f);
        panelAt(g,{x+8,y+35,436,205},palette,inset,4);
        g.setColour(colour(palette,track)); g.drawHorizontalLine(y+125,static_cast<float>(x+13),static_cast<float>(x+439));
        const auto& preview = previews[index];
        if (preview.loaded)
        {
            const auto r=region(index); const int frames=frameCount(index);
            const auto& v=views[index];
            const double startX=v.x(static_cast<double>(r.start)/frames), endX=v.x(static_cast<double>(r.end)/frames);
            const float left=static_cast<float>(x+13+426*std::clamp(startX,0.0,1.0));
            const float right=static_cast<float>(x+13+426*std::clamp(endX,0.0,1.0));
            g.setColour(colour(palette,role));
            for (int px=0;px<426;++px)
            {
                const auto range=waveColumns[index][static_cast<std::size_t>(px)];
                const float top=static_cast<float>(y+125)-range.getEnd()*82.0f;
                const float bottom=static_cast<float>(y+125)-range.getStart()*82.0f;
                g.drawVerticalLine(x+13+px,top,juce::jmax(top+1.0f,bottom));
            }
            g.setColour(colour(palette,inset).withAlpha(.65f));
            g.fillRect(static_cast<float>(x+13),static_cast<float>(y+41),left-(x+13),169.f);
            g.fillRect(right,static_cast<float>(y+41),static_cast<float>(x+439)-right,169.f);
            drawEnvelope(g,index,x,y,r,frames);
            if (playheads[index]>=0.0f)
            {
                const auto head=v.x(playheads[index]);
                if (head>=0.0 && head<=1.0)
                {
                    g.setColour(colour(palette,playheadCursor));
                    g.drawVerticalLine(x+13+juce::roundToInt(426*head),static_cast<float>(y+41),static_cast<float>(y+210));
                }
            }
            for (int marker=0;marker<2;++marker)
            {
                const double pos=marker?endX:startX;
                if (pos<0.0 || pos>1.0) continue;
                const float mx=static_cast<float>(x+13+426*pos);
                g.setColour(colour(palette,samplerTheme::cursor));
                g.drawLine(mx,static_cast<float>(y+41),mx,static_cast<float>(y+210),1.5f);
                g.fillPath(markerHandle(marker,mx,static_cast<float>(y)));
            }
            if(showLoop(index))
            {
                const auto loop=loopRegion(index);
                for(int marker=2;marker<4;++marker)
                {
                    const double pos=v.x(static_cast<double>(marker==2?loop.start:loop.end)/frames);
                    if(pos<0.0 || pos>1.0) continue;
                    const float mx=static_cast<float>(x+13+426*pos);
                    g.setColour(colour(palette,inset));
                    g.drawLine(mx,static_cast<float>(y+49),mx,static_cast<float>(y+202),3.f);
                    g.setColour(colour(palette,loopRole));
                    g.drawLine(mx,static_cast<float>(y+49),mx,static_cast<float>(y+202),2.f);
                    g.fillPath(markerHandle(marker,mx,static_cast<float>(y)));
                }
            }
            g.setColour(colour(palette,track)); g.fillRoundedRectangle(static_cast<float>(x+13),static_cast<float>(y+213),426.f,6.f,2.f);
            g.setColour(colour(palette,role).withAlpha(.8f));
            const float thumbWidth=std::max(4.0f,static_cast<float>(426*v.span));
            const float thumbLeft=std::clamp(static_cast<float>(x+13+426*(v.left+v.span*.5))-thumbWidth*.5f,static_cast<float>(x+13),static_cast<float>(x+439)-thumbWidth);
            g.fillRoundedRectangle(thumbLeft,static_cast<float>(y+213),thumbWidth,6.f,2.f);
            textAt(g,preview.name,{x+13,y+221,426,17},colour(palette,value),filenameFontSize,true);
        }
        else textAt(g,preview.error.isNotEmpty()?"SAMPLE MISSING / UNREADABLE":"NO SAMPLE LOADED",{x+15,y+48,422,169},colour(palette,text),12,true);
        for(int i=0;i<7;++i) { int dx=x+8+i*62; textAt(g,editName(i),{dx,y+243,62,15},colour(palette,text),10,true); textAt(g,editValue(index,i),{dx,y+259,62,15},colour(palette,value),valueFontSize,true); }
        panelAt(g,{x+8,y+280,218,82},palette,inset); panelAt(g,{x+232,y+280,212,82},palette,inset);
        textAt(g,"AMP ENVELOPE",{x+15,y+283,204,13},colour(palette,role),10,true);
        textAt(g,"CUTOFF / PAN MOD",{x+238,y+283,198,13},colour(palette,role),10,true);
        for(int c=13;c<15;++c)
        {
            const auto phaseButton=phaseBounds(c).translated(x,y);
            panelAt(g,phaseButton,palette,inset,3.f);
            const auto arrowCentre=phaseButton.toFloat().getCentre();
            const float direction=paramValue(index,controlID(index,c))>.5f?-1.f:1.f;
            juce::Path arrow;
            arrow.startNewSubPath(arrowCentre.x-3.f,arrowCentre.y+2.f*direction);
            arrow.lineTo(arrowCentre.x,arrowCentre.y-3.f*direction);
            arrow.lineTo(arrowCentre.x+3.f,arrowCentre.y+2.f*direction);
            g.setColour(colour(palette,value));
            g.strokePath(arrow,juce::PathStrokeType(1.3f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        }
        const char* ampNames[]={"A","D","S","R"};
        for(int i=0;i<4;++i) { drawControl(g,x,y,index,i,role,ampNames[i]); drawControl(g,x,y,index,activeLayerDial(index,9+i),role,controlTitle(index,9+i)); }
        for(int c=15;c<=16;++c)
        {
            g.setColour(colour(palette,paramValue(index,controlID(index,c))>.5f?sync:track));
            g.fillEllipse(modSyncLed(c).translated(x,y).toFloat());
        }
    }
    void drawEnvelope(juce::Graphics& g,int index,int x,int y,samplerAudio::Region r,int frames)
    {
        if(frames<=0 || r.end<=r.start) return;
        const auto ratio=std::pow(2.,paramValue(index,"tune")/12.);
        const double duration=1000.*(r.end-r.start)/std::max(1.,previews[index].rate*ratio);
        const auto points=samplerAudio::envelopePreview(duration,paramValue(index,"attack"),paramValue(index,"decay"),paramValue(index,"sustain")*.01,paramValue(index,"release"));
        const bool reverse=static_cast<int>(paramValue(index,"mode"))==2;
        juce::Path path;
        for(std::size_t i=0;i<points.size();++i)
        {
            const auto phase=reverse?1.-points[i].phase:points[i].phase;
            const double position=(r.start+phase*(r.end-r.start))/frames;
            const auto px=static_cast<float>(x+13+426*views[index].x(position));
            const auto py=static_cast<float>(y+202-153*points[i].level);
            if(i==0) path.startNewSubPath(px,py); else path.lineTo(px,py);
        }
        juce::Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(Rect(x+13,y+41,426,169));
        const auto ink=colour(palette,index==0?envelope1:envelope2);
        g.setColour(colour(palette,inset).withAlpha(.75f)); g.strokePath(path,juce::PathStrokeType(4.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        g.setColour(ink); g.strokePath(path,juce::PathStrokeType(1.6f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
    }
    void drawLayerOutput(juce::Graphics& g,int index)
    {
        const int x=8+458*index,y=63, left=index==0?8:628;
        const auto role=index==0?layer1:layer2;
        panelAt(g,{left+6,431,154,82},palette,inset); panelAt(g,{left+166,431,118,82},palette,inset);
        textAt(g,"FILTER",{left+10,434,90,13},colour(palette,role),10,true,juce::Justification::centredLeft);
        textAt(g,"OUTPUT",{left+172,434,108,13},colour(palette,role),10,true,juce::Justification::centredLeft);
        const char* types[]={"LP","HP","BP"};
        for(int c=1;c<=3;++c)
        {
            const auto filterCell=filterBounds(index,c).translated(x,y); const bool on=static_cast<int>(paramValue(index,"filter"))==c;
            const float cy=static_cast<float>(filterCell.getCentreY()),cx=static_cast<float>(filterCell.getX()+9);
            g.setColour(colour(palette,on?active:track)); g.drawEllipse(cx-4,cy-4,8,8,1.5f);
            if(on) g.fillEllipse(cx-2.4f,cy-2.4f,4.8f,4.8f);
            textAt(g,types[c-1],filterCell.withTrimmedLeft(20),colour(palette,text),9,true,juce::Justification::centredLeft);
        }
        drawControl(g,x,y,index,5,role,"CUT"); drawControl(g,x,y,index,6,role,"RES");
        drawControl(g,x,y,index,7,role,"PAN"); drawControl(g,x,y,index,8,role,"VOL");
    }
    void drawControl(juce::Graphics& g,int x,int y,int index,int c,Role role,const char* name)
    {
        dialAt(g,controlBounds(index,c).translated(x,y),palette,role,name,controlReadout(index,c),layerParameter(index,c)->getValue());
    }
    void drawDelay(juce::Graphics& g)
    {
        panelAt(g,{304,437,318,82},palette,inset);
        const auto label=delaySyncLabel();
        textAt(g,"SYNC",label,colour(palette,text),10,true,juce::Justification::centredLeft);
        g.setColour(colour(palette,paramValue(2,"sync")>.5f?sync:track)); g.fillEllipse(syncLed(label).toFloat());
        textAt(g,"DELAY",delayTitle(),colour(palette,accent),11,true);
        g.setColour(colour(palette,paramValue(2,"enabled")>.5f?active:track)); g.fillEllipse(delayLed().toFloat());
        for(int i=0;i<5;++i) { const int c=i==1 && paramValue(2,"sync")>.5f?5:i; drawControl(g,0,0,2,c,i==0?layer1:i==4?layer2:accent,controlTitle(2,c)); }
    }
    // All sequencer drawing and hit-testing share the same grid coordinates.
    static constexpr int gridX=147, gridW=640, cellW=20, seqY=63, seqGap=231;
    static int sequenceAt(juce::Point<int> p) {return Rect(8,63,910,225).contains(p)?0:Rect(8,294,910,225).contains(p)?1:-1;}
    static juce::Point<int> sequenceLocal(int layer,juce::Point<int> p) {return p-juce::Point<int>(0,layer*seqGap);}
    static constexpr int laneY[4]={58,126,159,185}, laneH[4]={63,29,23,23};
    static Rect seqCell(int step,int lane) { return lane==4?Rect(gridX+step*cellW,seqY+38,cellW-1,17):Rect(gridX+step*cellW,seqY+laneY[lane],cellW-1,laneH[lane]); }
    // Right-hand lane actions: one geometry source for drawing, hits and help.
    static constexpr int actionLanes[3]={4,0,1};
    static constexpr int actionY[3]={38,88,137};
    static Rect seqActionBounds(int row,bool reset) {return {reset?855:798,seqY+actionY[row],reset?53:52,20};}
    static Rect seqResetAllBounds() {return {798,seqY+185,110,23};}
    static int seqActionAt(juce::Point<int> pos)
    {
        for(int row=0;row<3;++row) for(int button=0;button<2;++button)
            if(seqActionBounds(row,button==1).contains(pos)) return 2*row+button;
        return seqResetAllBounds().contains(pos)?6:-1;
    }
    static Rect seqLengthBounds() {return {gridX,seqY+12,gridW,4};}
    bool seqLengthHit(int layer,juce::Point<int> p) const { const auto x=gridX+static_cast<int>(actual(sequenceControl(layer,3)))*cellW; return seqLengthBounds().contains(p) || juce::Point<float>(static_cast<float>(x),static_cast<float>(seqY+14)).getDistanceFrom(p.toFloat())<=5.f; }
    static Rect seqRateBounds() {return {21,seqY+55,83,71};}
    static Rect seqTitleLabel() {return {34,seqY+7,65,18};}
    static Rect seqOnLed() {return {20,seqY+11,9,9};}
    static bool seqOnHit(int layer,juce::Point<int> p) {return ledLabelHit(p,seqOnLed(),seqTitleLabel(),"SEQ "+juce::String(layer+1),13);}
    static Rect seqSyncLabel() {return syncLabel(seqRateBounds().getCentreX(),seqY+141);}
    static bool seqSyncHit(juce::Point<int> p) {const auto label=seqSyncLabel(); return ledLabelHit(p,syncLed(label),label,"SYNC",10);}
    juce::String seqRateValue(int layer) const {const int rate=std::clamp(static_cast<int>(actual(sequenceControl(layer,2))),0,samplerSequence::rateCount-1); return actual(sequenceControl(layer,1))>.5f?juce::String(samplerSequence::rateNames[rate]):juce::String(samplerSequence::beats[rate]*500.,1)+" ms";}
    bool seqRateHit(int layer,juce::Point<int> p) const {return dialHit(seqRateBounds(),p,"RATE",seqRateValue(layer));}
    juce::RangedAudioParameter* sequenceControl(int layer,int c) const {return processor.parameters.getParameter(SamplerAudioProcessor::sequenceControlID(layer,c));}
    juce::RangedAudioParameter* sequenceStep(int layer,int step,int lane) const {return processor.parameters.getParameter(SamplerAudioProcessor::sequenceStepID(layer,step,lane));}
    static float actual(juce::RangedAudioParameter* p) {return p->convertFrom0to1(p->getValue());}
    static void setSeqValue(juce::RangedAudioParameter* p,float v)
    {
        p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(v)); p->endChangeGesture();
    }
    void endSequenceDrag()
    {
        if(seqDragParam) seqDragParam->endChangeGesture();
        seqDragParam=nullptr; seqDragLane=-1; seqDragStep=-1;
    }
    void beginSequenceDrag(int layer,juce::RangedAudioParameter* p,int lane,int step,juce::Point<int> pos)
    {
        endSequenceDrag(); seqDragLayer=layer; seqDragParam=p; seqDragLane=lane; seqDragStep=step; p->beginChangeGesture();
        lastVelocityPos=pos;
        applySequenceDrag(pos);
    }
    void applySequenceDrag(juce::Point<int> pos)
    {
        if(!seqDragParam) return;
        if(seqDragLane==0)
        {
            // Fill intervening columns, even when the OS coalesces fast drag events.
            const int target=std::clamp((pos.x-gridX)/cellW,0,31);
            const int first=seqDragStep, direction=target>=first?1:-1;
            for(int step=first;;step+=direction)
            {
                if(step!=seqDragStep)
                {
                    seqDragParam->endChangeGesture(); seqDragStep=step;
                    seqDragParam=sequenceStep(seqDragLayer,step,0); seqDragParam->beginChangeGesture();
                }
                const auto cell=seqCell(step,0);
                const double t=first==target?1.:static_cast<double>(step-first)/(target-first);
                const double y=lastVelocityPos.y+(pos.y-lastVelocityPos.y)*t;
                const float v=static_cast<float>(std::round(std::clamp((cell.getBottom()-1-y)/(cell.getHeight()-1),0.,1.)*100.));
                seqDragParam->setValueNotifyingHost(seqDragParam->convertTo0to1(v));
                if(step==target) break;
            }
            lastVelocityPos=pos; repaint(); return;
        }
        int v=1;
        if(seqDragLane==-1) v=std::clamp((pos.x-gridX+cellW/2)/cellW,1,32);
        else if(seqDragLane==-2) v=std::clamp(seqRateOrigin+juce::roundToInt((seqRateDragY-pos.y)/18.f),0,samplerSequence::rateCount-1);
        else
        {
            const auto cell=seqCell(seqDragStep,seqDragLane);
            if(seqDragLane==0) v=juce::roundToInt(std::clamp(static_cast<float>(cell.getBottom()-1-pos.y)/static_cast<float>(cell.getHeight()-1),0.f,1.f)*100.f);
            else v=1+juce::roundToInt(std::clamp(static_cast<float>(cell.getBottom()-1-pos.y)/static_cast<float>(cell.getHeight()-1),0.f,1.f)*199.f);
        }
        seqDragParam->setValueNotifyingHost(seqDragParam->convertTo0to1(static_cast<float>(v)));
        if(seqDragLane>=0) help=sequenceHelp(seqCell(seqDragStep,seqDragLane).getCentre()+juce::Point<int>(0,seqDragLayer*seqGap));
        repaint();
    }
    static bool seqHit(juce::Point<int> pos,int& step,int& lane)
    {
        if(pos.x<gridX || pos.x>=gridX+gridW) return false;
        step=(pos.x-gridX)/cellW;
        for(lane=0;lane<samplerSequence::laneCount;++lane) if(seqCell(step,lane).contains(pos)) return true;
        return false;
    }
    void sequenceMenu(int layer,int step,int lane)
    {
        const bool rate=lane==-1, length=lane==-2;
        const int lo=rate?0:length?1:samplerSequence::laneMin[lane],hi=rate?samplerSequence::rateCount-1:length?32:samplerSequence::laneMax[lane];
        auto* p=rate?sequenceControl(layer,2):length?sequenceControl(layer,3):sequenceStep(layer,step,lane);
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        for(int v=lo;v<=hi;++v)
            menu.addItem(v-lo+1,rate?(actual(sequenceControl(layer,1))>.5f?juce::String(samplerSequence::rateNames[v]):juce::String(samplerSequence::beats[v]*500.,1)+" ms"):juce::String(v),true,static_cast<int>(actual(p))==v);
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,layer,rate,length,step,lane,lo,hi](int id) mutable
        {
            if(safe==nullptr || id<1 || id>hi-lo+1) return;
            setSeqValue(rate?safe->sequenceControl(layer,2):length?safe->sequenceControl(layer,3):safe->sequenceStep(layer,step,lane),static_cast<float>(lo+id-1)); safe->repaint();
        });
    }
    // A fresh, sorted tree on every opening; folders with no XML files are omitted.
    // Skip symbolic links to avoid recursive directory cycles.
    static void appendThemes(juce::PopupMenu& menu, const juce::File& folder,
                             juce::Array<juce::File>& files, const juce::File& selectedFile)
    {
        juce::Array<juce::File> directories, documents;
        folder.findChildFiles(directories,juce::File::findDirectories,false);
        folder.findChildFiles(documents,juce::File::findFiles,false);
        struct ByName
        {
            int compareElements(const juce::File& lhs,const juce::File& rhs) const
            { return lhs.getFileName().compareIgnoreCase(rhs.getFileName()); }
        } byName;
        directories.sort(byName); documents.sort(byName);
        for(const auto& directory:directories)
        {
            if(directory.isSymbolicLink()) continue;
            juce::PopupMenu submenu;
            const auto before=files.size();
            appendThemes(submenu,directory,files,selectedFile);
            if(files.size()>before) menu.addSubMenu(directory.getFileName(),submenu);
        }
        for(const auto& file:documents)
        {
            if(!file.hasFileExtension("xml")) continue;
            files.add(file);
            menu.addItem(files.size(),file.getFileNameWithoutExtension(),true,file==selectedFile);
        }
    }
    void showThemeMenu(juce::Component* target)
    {
        if(closing || chooser || overwriteWindow || themeMenuOpen || zoomMenuOpen) return;
        const auto folder=processor.shareDirectory(true);
        if(folder.createDirectory().failed()) { shareStatus(ShareKind::theme,"Unable to open the Themes folder."); return; }
        juce::Array<juce::File> files;
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        appendThemes(menu,folder,files,processor.themeFile);
        if(files.isEmpty()) menu.addItem(1,"No XML themes found",false);
        themeMenuOpen=true; updateThemeStacking();
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target)
            .withTargetScreenArea(target->getScreenBounds()).withMinimumWidth(120),
            [safe,files](int result) mutable
            {
                if(safe==nullptr || safe->closing) return;
                safe->themeMenuOpen=false;
                if(safe->theme.isVisible() && result>0 && result<=files.size()) safe->loadShareFile(ShareKind::theme,0,files[result-1]);
                safe->updateThemeStacking();
            });
    }
    static juce::String shareExtension(ShareKind kind)
    { return isPreset(kind)?".preset":kind==ShareKind::theme?".xml":kind==ShareKind::pattern?".pattern":".mid"; }
    static juce::String shareLabel(ShareKind kind)
    { return isPreset(kind)?"Preset":kind==ShareKind::theme?"Theme":kind==ShareKind::pattern?"Pattern":"MIDI"; }
    juce::File& associatedFile(ShareKind kind,int layer)
    { return isPreset(kind)?processor.presetFile:kind==ShareKind::theme?processor.themeFile:processor.patternFiles[static_cast<std::size_t>(layer)]; }
    void shareStatus(ShareKind kind,const juce::String& status)
    { help=shareLabel(kind).toUpperCase()+" | "+status; repaint(); }
    void applyPattern(int layer,const samplerSequence::Pattern& pattern,bool saved)
    {
        endSequenceDrag();
        setSeqValue(sequenceControl(layer,1),pattern.sync?1.f:0.f);
        setSeqValue(sequenceControl(layer,2),static_cast<float>(pattern.rate));
        setSeqValue(sequenceControl(layer,3),static_cast<float>(pattern.length));
        for(int step=0;step<samplerSequence::stepCount;++step)
            for(int lane=0;lane<samplerSequence::laneCount;++lane)
                setSeqValue(sequenceStep(layer,step,lane),static_cast<float>(samplerFiles::laneValue(pattern.steps[static_cast<std::size_t>(step)],lane)));
        if(saved) processor.captureSavedSequence(layer);
        repaint();
    }
    void loadShareFile(ShareKind kind,int layer,const juce::File& file)
    {
        bool success=false;
        if(isPreset(kind))
        {
            const auto error=processor.loadPreset(file);
            if(error.isNotEmpty()) {shareStatus(kind,error); return;}
            refresh(); presetBrowser.syncLoadedPreset(); success=true;
        }
        else if(kind==ShareKind::theme)
        {
            Palette next{};
            if(samplerFiles::readTheme(file,next)) { processor.setPalette(next); refresh(); theme.refresh(); success=true; }
        }
        else if(kind==ShareKind::pattern)
        {
            samplerSequence::Pattern next;
            if(samplerFiles::readPattern(file,next)) { applyPattern(layer,next,true); success=true; }
        }
        if(success) associatedFile(kind,layer)=file;
        shareStatus(kind,success?"Loaded "+file.getFileName():"Invalid or unreadable file; current settings unchanged.");
    }
    void commitShareFile(ShareKind kind,int layer,const juce::File& file)
    {
        bool success=false;
        if(isPreset(kind))
        {
            const auto error=processor.savePreset(file,kind==ShareKind::collectedPreset);
            if(error.isNotEmpty()) {shareStatus(kind,error); return;}
            presetBrowser.refresh(); success=true;
        }
        else if(kind==ShareKind::theme) success=samplerFiles::writeTheme(file,processor.getInterface().colours);
        else if(kind==ShareKind::pattern) success=samplerFiles::writePattern(file,processor.sequencePattern(layer));
        else success=samplerFiles::writeMidi(file,processor.sequencePattern(layer),static_cast<int>(paramValue(layer,"root")));
        if(success && kind!=ShareKind::midi)
        {
            associatedFile(kind,layer)=file;
            if(kind==ShareKind::pattern) processor.captureSavedSequence(layer);
        }
        shareStatus(kind,success?"Saved "+file.getFileName():"Unable to save file.");
    }
    void confirmShareSave(ShareKind kind,int layer,juce::File file,bool confirmEvenIfMissing=false)
    {
        if(closing || overwriteWindow || file==juce::File{}) return;
        file=file.withFileExtension(shareExtension(kind));
        if(!file.exists() && !confirmEvenIfMissing) { commitShareFile(kind,layer,file); return; }
        if(file.exists() && !file.existsAsFile()) { shareStatus(kind,"The destination is not a file."); return; }
        const bool replacing=file.existsAsFile();
        overwriteWindow=std::make_unique<juce::AlertWindow>((replacing?"Overwrite ":"Save ")+shareLabel(kind)+"?",
            (replacing?juce::String("Replace the existing file '"):juce::String("Save the current file as '"))+file.getFileName()+"'?",juce::AlertWindow::WarningIcon,kind==ShareKind::theme && theme.isVisible()?static_cast<juce::Component*>(&theme):this);
        overwriteWindow->setLookAndFeel(&look);
        overwriteWindow->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey,0,0));
        overwriteWindow->addButton(replacing?"Overwrite":"Save",1);
        updateThemeStacking();
        juce::Component::SafePointer<Canvas> safe(this);
        overwriteWindow->enterModalState(true,juce::ModalCallbackFunction::create([safe,kind,layer,file](int result) mutable
        {
            if(safe==nullptr || safe->closing || !safe->overwriteWindow) return;
            safe->overwriteWindow->setLookAndFeel(nullptr); safe->overwriteWindow.reset();
            if(result==1) safe->commitShareFile(kind,layer,file);
            safe->updateThemeStacking();
        }),false);
    }
    void chooseShareFile(ShareKind kind,int layer,bool writing)
    {
        if(closing || chooser || overwriteWindow || themeMenuOpen) return;
        auto folder=isPreset(kind)?processor.presetDirectory():processor.shareDirectory(kind==ShareKind::theme);
        if(folder.createDirectory().failed())
        {
            if(kind==ShareKind::theme) { shareStatus(kind,"Unable to create the Themes folder."); return; }
            folder=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        }
        const auto associated=associatedFile(kind,layer);
        if(associated!=juce::File{} && (kind!=ShareKind::theme || associated.getParentDirectory().isDirectory())) folder=associated.getParentDirectory();
        if(isPreset(kind) && presetBrowser.currentFolder().isDirectory()) folder=presetBrowser.currentFolder();
        auto initial=folder;
        if(writing) initial=folder.getChildFile(associated!=juce::File{}?associated.getFileNameWithoutExtension()+shareExtension(kind):shareLabel(kind)+shareExtension(kind));
        chooser=std::make_unique<juce::FileChooser>((writing?"Save ":"Load ")+shareLabel(kind),initial,"*"+shareExtension(kind));
        updateThemeStacking();
        juce::Component::SafePointer<Canvas> safe(this);
        chooser->launchAsync((writing?juce::FileBrowserComponent::saveMode:juce::FileBrowserComponent::openMode)|juce::FileBrowserComponent::canSelectFiles,
            [safe,kind,layer,writing](const juce::FileChooser& fc) mutable
            {
                const auto file=fc.getResult();
                juce::MessageManager::callAsync([safe,kind,layer,writing,file]() mutable
                {
                    if(safe==nullptr || safe->closing) return;
                    safe->chooser.reset();
                    if(file!=juce::File{})
                    {
                        if(writing) safe->confirmShareSave(kind,layer,file); else safe->loadShareFile(kind,layer,file);
                    }
                    safe->updateThemeStacking();
                });
            });
    }
    void saveShareFile(ShareKind kind,int layer,bool saveAs)
    {
        if(closing || chooser || overwriteWindow || themeMenuOpen) return;
        const auto file=associatedFile(kind,layer);
        if(saveAs || kind==ShareKind::midi || file==juce::File{}) chooseShareFile(kind,layer,true);
        else confirmShareSave(kind,layer,file,kind==ShareKind::theme);
    }
    void showPresets(bool show)
    {
        processor.clearRestoredPresetAssociation();
        if(show) {endMasterDrag(); endBoundaryDrag(); endSequenceDrag(); closeNumber(false); presetBrowser.open(); presetBrowser.setVisible(true); presetBrowser.toFront(false);}
        else presetBrowser.setVisible(false);
        repaint();
    }
    void browsePreset(int direction)
    {
        if(closing || chooser || overwriteWindow) return;
        processor.clearRestoredPresetAssociation();
        const auto current=processor.presetFile;
        auto folder=current==juce::File{}?processor.presetDirectory():current.getParentDirectory();
        if(!presetBrowser.isVisible() && !folder.isDirectory()) return;
        juce::Array<juce::File> files;
        if(presetBrowser.isVisible()) files=presetBrowser.visiblePresets();
        else
        {
            folder.findChildFiles(files,juce::File::findFiles,false,"*.preset");
            std::sort(files.begin(),files.end(),[](const juce::File& a,const juce::File& b){return a.getFileName().compareNatural(b.getFileName())<0;});
        }
        if(files.isEmpty()) return;
        const int index=files.indexOf(current);
        const int next=index<0?(direction>0?0:files.size()-1):(index+direction+files.size())%files.size();
        loadShareFile(ShareKind::preset,0,files[next]);
    }
    void openPresetContext(const juce::File& file,const juce::File& folder)
    {
        if(closing || chooser || overwriteWindow) return;
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        const bool valid=file.existsAsFile() && file.hasFileExtension(".preset");
        if(valid) menu.addItem(1,"Copy");
        menu.addItem(2,"Paste",copiedPreset.existsAsFile() && folder.isDirectory());
        if(valid) {menu.addSeparator(); menu.addItem(3,"Delete");}
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,file,folder](int result) mutable
        {
            if(safe==nullptr || safe->closing) return;
            if(result==1) {safe->copiedPreset=file; safe->shareStatus(ShareKind::preset,"Copied "+file.getFileName());}
            else if(result==2) safe->pastePreset(folder);
            else if(result==3) safe->confirmDeletePreset(file);
        });
    }
    void pastePreset(const juce::File& folder)
    {
        const auto root=processor.presetDirectory();
        if(!copiedPreset.existsAsFile() || !folder.isDirectory() || (folder!=root && !folder.isAChildOf(root))) return;
        const auto base=copiedPreset.getFileNameWithoutExtension();
        auto target=folder.getChildFile(base+".preset");
        if(target.exists()) target=folder.getChildFile(base+" Copy.preset");
        for(int n=2;target.exists();++n) target=folder.getChildFile(base+" Copy "+juce::String(n)+".preset");
        const auto error=SamplerAudioProcessor::copyPresetFile(copiedPreset,target);
        if(error.isEmpty()) presetBrowser.refresh();
        shareStatus(ShareKind::preset,error.isEmpty()?"Pasted "+target.getFileName():error);
    }
    void confirmDeletePreset(const juce::File& file)
    {
        if(closing || chooser || overwriteWindow || !file.existsAsFile() || !file.hasFileExtension(".preset") || !file.isAChildOf(processor.presetDirectory())) return;
        overwriteWindow=std::make_unique<juce::AlertWindow>("Delete Preset?","Move '"+file.getFileName()+"' to the Recycle Bin or Trash?",juce::AlertWindow::WarningIcon,this);
        overwriteWindow->setLookAndFeel(&look);
        overwriteWindow->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey,0,0));
        overwriteWindow->addButton("Delete",1);
        updateThemeStacking();
        juce::Component::SafePointer<Canvas> safe(this);
        overwriteWindow->enterModalState(true,juce::ModalCallbackFunction::create([safe,file](int result) mutable
        {
            if(safe==nullptr || safe->closing || !safe->overwriteWindow) return;
            safe->overwriteWindow->setLookAndFeel(nullptr); safe->overwriteWindow.reset();
            safe->updateThemeStacking();
            if(result!=1) return;
            if(!file.existsAsFile() || !file.isAChildOf(safe->processor.presetDirectory()) || !file.moveToTrash())
            {safe->shareStatus(ShareKind::preset,"Unable to move preset to the Recycle Bin."); return;}
            if(safe->copiedPreset==file) safe->copiedPreset=juce::File{};
            if(safe->processor.presetFile==file) {safe->processor.presetFile=juce::File{}; safe->processor.presetCollect=false;}
            safe->shareStatus(ShareKind::preset,"Deleted "+file.getFileName());
            safe->presetBrowser.removeFavourite(file); safe->presetBrowser.refresh();
        }),false);
    }
    void openPresetMenu()
    {
        if(closing || chooser || overwriteWindow) return;
        processor.clearRestoredPresetAssociation();
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        menu.addItem(1,"Load"); menu.addItem(2,"Save"); menu.addItem(3,"Save As");
        menu.addSeparator(); menu.addItem(4,"Save As with Samples"); menu.addSeparator(); menu.addItem(5,"Init");
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe](int result) mutable
        {
            if(safe==nullptr || safe->closing) return;
            const auto kind=safe->processor.presetCollect?ShareKind::collectedPreset:ShareKind::preset;
            switch(result)
            {
                case 1: safe->chooseShareFile(ShareKind::preset,0,false); break;
                case 2: safe->saveShareFile(kind,0,false); break;
                case 3: safe->saveShareFile(ShareKind::preset,0,true); break;
                case 4: safe->saveShareFile(ShareKind::collectedPreset,0,true); break;
                case 5: safe->processor.initPreset(); safe->refresh(); safe->presetBrowser.refresh(); safe->shareStatus(ShareKind::preset,"Initialised."); break;
                default: break;
            }
        });
    }
    void openPatternMenu(int layer)
    {
        juce::PopupMenu menu; menu.setLookAndFeel(&look);
        menu.addItem(1,"Copy"); menu.addItem(2,"Paste",copiedPattern.has_value()); menu.addSeparator();
        menu.addItem(3,"Load"); menu.addItem(4,"Save"); menu.addItem(5,"Save As"); menu.addSeparator(); menu.addItem(6,"Save As MIDI");
        juce::Component::SafePointer<Canvas> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options(),[safe,layer](int id) mutable
        {
            if(safe==nullptr || safe->closing) return;
            switch(id)
            {
                case 1: safe->copiedPattern=safe->processor.sequencePattern(layer); safe->shareStatus(ShareKind::pattern,"Copied sequence "+juce::String(layer+1)+"."); break;
                case 2: if(safe->copiedPattern) { safe->applyPattern(layer,*safe->copiedPattern,false); safe->shareStatus(ShareKind::pattern,"Pasted into sequence "+juce::String(layer+1)+"."); } break;
                case 3: safe->chooseShareFile(ShareKind::pattern,layer,false); break;
                case 4: safe->saveShareFile(ShareKind::pattern,layer,false); break;
                case 5: safe->saveShareFile(ShareKind::pattern,layer,true); break;
                case 6: safe->saveShareFile(ShareKind::midi,layer,true); break;
                default: break;
            }
        });
    }
    void resetSequence(int layer,int lane,bool randomise)
    {
        juce::Random rng;
        for(int step=0;step<32;++step) for(int l=0;l<samplerSequence::laneCount;++l)
        {
            if(lane>=0 && l!=lane) continue;
            const int v=randomise?samplerSequence::laneMin[l]+rng.nextInt(samplerSequence::laneMax[l]-samplerSequence::laneMin[l]+1):samplerSequence::laneInit[l];
            setSeqValue(sequenceStep(layer,step,l),static_cast<float>(v));
        }
        repaint();
    }
    void sequenceMouseDown(const juce::MouseEvent& e)
    {
        const int layer=sequenceAt(e.getPosition()); if(layer<0) return;
        const auto pos=sequenceLocal(layer,e.getPosition());
        if(seqLengthHit(layer,pos))
        {
            if(e.mods.isPopupMenu()) sequenceMenu(layer,-1,-2);
            else if(e.mods.isMiddleButtonDown()) setSeqValue(sequenceControl(layer,3),16.f);
            else if(e.mods.isLeftButtonDown() && e.getNumberOfClicks()>1) setSeqValue(sequenceControl(layer,3),processor.savedSequenceControl(layer,3));
            else if(e.mods.isLeftButtonDown()) beginSequenceDrag(layer,sequenceControl(layer,3),-1,-1,pos);
        }
        else if(seqRateHit(layer,pos))
        {
            if(e.mods.isMiddleButtonDown()) setSeqValue(sequenceControl(layer,2),static_cast<float>(samplerSequence::defaultRate));
            else if(e.mods.isLeftButtonDown() && e.getNumberOfClicks()>1) setSeqValue(sequenceControl(layer,2),processor.savedSequenceControl(layer,2));
            else if(e.mods.isPopupMenu()) sequenceMenu(layer,-1,-1);
            else if(e.mods.isLeftButtonDown()) { seqRateOrigin=static_cast<int>(actual(sequenceControl(layer,2))); seqRateDragY=pos.y; beginSequenceDrag(layer,sequenceControl(layer,2),-2,-1,pos); }
        }
        else if(seqOnHit(layer,pos) && e.mods.isLeftButtonDown()) setSeqValue(sequenceControl(layer,0),actual(sequenceControl(layer,0))>.5f?0.f:1.f);
        else if(seqSyncHit(pos) && e.mods.isLeftButtonDown()) setSeqValue(sequenceControl(layer,1),actual(sequenceControl(layer,1))>.5f?0.f:1.f);
        else if(e.mods.isLeftButtonDown() && Rect(21,seqY+177,89,24).contains(pos)) openPatternMenu(layer);
        else if(const int action=seqActionAt(pos); action>=0 && e.mods.isLeftButtonDown())
        {
            if(action==6) resetSequence(layer,-1,false);
            else resetSequence(layer,actionLanes[action/2],action%2==0);
        }
        else
        {
            int step=-1,lane=-1;
            if(seqHit(pos,step,lane))
            {
                auto* p=sequenceStep(layer,step,lane);
                if(e.mods.isMiddleButtonDown()) setSeqValue(p,static_cast<float>(samplerSequence::laneInit[lane]));
                else if(e.mods.isPopupMenu()) { if(lane==2 || lane==3) sequenceMenu(layer,step,lane); }
                else if(e.mods.isLeftButtonDown())
                {
                    if(lane==4) setSeqValue(p,actual(p)>.5f?0.f:1.f);
                    else if(lane>=2) sequenceMenu(layer,step,lane);
                    else if(e.getNumberOfClicks()>1) setSeqValue(p,processor.savedSequenceStep(layer,step,lane));
                    else beginSequenceDrag(layer,p,lane,step,pos);
                }
            }
        }
        repaint();
    }
    void sequenceMouseDrag(const juce::MouseEvent& e) {if(seqDragParam) applySequenceDrag(sequenceLocal(seqDragLayer,e.getPosition()));}
    void sequenceWheel(const juce::MouseEvent& e,const juce::MouseWheelDetails& wheel)
    {
        if(std::abs(wheel.deltaY)<.0001f || seqDragParam) return;
        const int layer=sequenceAt(e.getPosition()); if(layer<0) return;
        const auto pos=sequenceLocal(layer,e.getPosition()); const int d=wheel.deltaY>0?1:-1;
        if(seqLengthHit(layer,pos)) setSeqValue(sequenceControl(layer,3),std::clamp(actual(sequenceControl(layer,3))+static_cast<float>(d),1.f,32.f));
        else if(seqRateHit(layer,pos))
        {
            const auto now=juce::Time::getMillisecondCounter();
            if(layer==seqWheelLayer && d==seqWheelDir && now-seqWheelTime<100u) return;
            seqWheelLayer=layer; seqWheelDir=d; seqWheelTime=now;
            setSeqValue(sequenceControl(layer,2),std::clamp(actual(sequenceControl(layer,2))+static_cast<float>(d),0.f,static_cast<float>(samplerSequence::rateCount-1)));
        }
        else
        {
            int step=-1,lane=-1;
            if(seqHit(pos,step,lane)) setSeqValue(sequenceStep(layer,step,lane),std::clamp(actual(sequenceStep(layer,step,lane))+static_cast<float>(d*(lane<2&&!e.mods.isShiftDown()?5:1)),static_cast<float>(samplerSequence::laneMin[lane]),static_cast<float>(samplerSequence::laneMax[lane])));
        }
        repaint();
    }
    juce::String sequenceHelp(juce::Point<int> pos) const
    {
        const int layer=sequenceAt(pos); if(layer<0) return "SEQUENCERS | Independent melodic patterns for each sample player.";
        pos=sequenceLocal(layer,pos);
        if(seqOnHit(layer,pos)) return "SEQUENCE "+juce::String(layer+1)+" | Hold a MIDI key to trigger the melodic pattern instead of direct playback.";
        if(seqRateHit(layer,pos)) return "RATE | 1/64T to two bars; drag, wheel or right-click.";
        if(seqSyncHit(pos)) return "SYNC | Follow host tempo; when off use a fixed 120 BPM clock.";
        if(seqLengthHit(layer,pos)) return "LENGTH | Drag to select one to 32 steps.";
        int glideStep=-1, glideLane=-1;
        if(seqHit(pos,glideStep,glideLane) && glideLane==4) return "GLIDE | Slide this held note into the next sounding step without retriggering.";
        if(Rect(21,seqY+177,89,24).contains(pos)) return "PATTERN | Copy, paste, load, save, save as or export MIDI.";
        int step=-1,lane=-1;
        if(seqHit(pos,step,lane) && lane<4)
        {
            const char* const names[]={"VELOCITY","DURATION","SEMITONE","OCTAVE"};
            const char* const helpText[]={"Note strength; zero is a rest. Paint across steps or scroll.","Gate length as a percentage of one step, 1–200%. Drag or scroll.","Transpose relative to the held key by up to eleven semitones; click for menu.","Transpose relative to the held key by up to three octaves; click for menu."};
            return juce::String(names[lane])+" | Step "+juce::String(step+1)+": "+juce::String(static_cast<int>(actual(sequenceStep(layer,step,lane))))+(lane<2?"%. ":". ")+helpText[lane];
        }
        if(const int action=seqActionAt(pos); action>=0)
        {
            if(action==6) return "RESET ALL | Restore all five pattern lanes to their factory values.";
            const char* const names[]={"GLIDE","VELOCITY","DURATION"};
            return juce::String(names[action/2])+(action%2==0?" RAND | Randomise all 32 steps.":" RESET | Restore all 32 steps to their factory values.");
        }
        return "SEQUENCE "+juce::String(layer+1)+" | Last held MIDI key supplies the base pitch.";
    }
    void drawSequence(juce::Graphics& g, Rect b, int index)
    {
        const auto role=index==0?layer1:layer2; const int x=b.getX(),y=b.getY(); panelAt(g,b,palette);
        g.setColour(colour(palette,role).withAlpha(.65f)); g.drawRoundedRectangle(b.toFloat().reduced(.5f),5.f,1.f);
        const auto pattern=processor.sequencePattern(index);
        const int playing=processor.sequencePlayhead(index);
        const int dy=index*seqGap;
        textAt(g,"SEQ "+juce::String(index+1),seqTitleLabel().translated(0,dy),colour(palette,role),13,true,juce::Justification::centredLeft);
        g.setColour(colour(palette,pattern.enabled?active:track)); g.fillEllipse(seqOnLed().translated(0,dy).toFloat());
        const int rate=std::clamp(pattern.rate,0,samplerSequence::rateCount-1);
        const juce::String rateValue=pattern.sync?juce::String(samplerSequence::rateNames[rate]):juce::String(samplerSequence::beats[rate]*500.,1)+" ms";
        dialAt(g,{x+13,y+55,83,71},palette,role,"RATE",rateValue,static_cast<float>(rate)/(samplerSequence::rateCount-1),inset,text);
        const auto label=seqSyncLabel().translated(0,dy);
        g.setColour(colour(palette,pattern.sync?sync:track)); g.fillEllipse(syncLed(label).toFloat());
        textAt(g,"SYNC",label,colour(palette,text),10,true,juce::Justification::centredLeft);
        boxAt(g,{x+13,y+177,89,24},palette,"PATTERN",text);
        textAt(g,"LEN",{x+105,y+6,32,14},colour(palette,text),10,true,juce::Justification::centredRight);
        g.setColour(colour(palette,track)); g.fillRoundedRectangle(static_cast<float>(gridX),static_cast<float>(y+12),640,4,2);
        g.setColour(colour(palette,role)); g.fillRoundedRectangle(static_cast<float>(gridX),static_cast<float>(y+12),static_cast<float>(pattern.length*cellW),4,2);
        g.fillEllipse(static_cast<float>(gridX+pattern.length*cellW-5),static_cast<float>(y+9),10,10);
        textAt(g,"GLIDE",{x+101,y+38,34,17},colour(palette,text),10,true,juce::Justification::centredRight);
        const char* lanes[]={"VEL","DUR","SEMI","OCT"};
        for(int r=0;r<4;++r) textAt(g,lanes[r],{x+101,y+laneY[r],34,laneH[r]},colour(palette,text),10,true,juce::Justification::centredRight);
        for(int i=0;i<32;++i)
        {
            const int cx=gridX+i*cellW; const bool lit=pattern.enabled && i<pattern.length;
            if(i%4==0) textAt(g,juce::String(i+1),{cx,y+21,cellW,13},colour(palette,value),stepValueFontSize,true);
            const auto glideCell=seqCell(i,4).translated(0,y-seqY);
            panelAt(g,glideCell,palette,inset,2);
            const auto& step=pattern.steps[static_cast<std::size_t>(i)];
            if(step.glide)
            {
                g.setColour(colour(palette,role).withAlpha(lit?1.f:.4f));
                const float ax=static_cast<float>(cx+4), ay=static_cast<float>(y+46);
                g.drawLine(ax,ay,ax+10.f,ay,1.5f); g.drawLine(ax+6.f,ay-4.f,ax+10.f,ay,1.5f); g.drawLine(ax+6.f,ay+4.f,ax+10.f,ay,1.5f);
            }
            if(i==playing) {g.setColour(colour(palette,playheadCursor)); g.drawRoundedRectangle(glideCell.toFloat().reduced(.5f),2,1);}
            const int values[]={step.velocity,step.duration,step.semitone,step.octave};
            for(int r=0;r<4;++r)
            {
                auto cell=seqCell(i,r).translated(0,y-seqY); panelAt(g,cell,palette,inset,2);
                if(r<2)
                {
                    auto bar=cell.reduced(2);
                    const float fraction=static_cast<float>(values[r])/(r==0?100.f:200.f);
                    const int h=juce::roundToInt(bar.getHeight()*fraction);
                    bar.removeFromTop(bar.getHeight()-h);
                    g.setColour(colour(palette,role).withAlpha(lit?(r==0?.85f:.48f):(r==0?.23f:.12f))); g.fillRoundedRectangle(bar.toFloat(),1);
                }
                else if(values[r]==0)
                {
                    g.setColour(colour(palette,text).withAlpha(lit?1.f:.5f));
                    const auto c=cell.toFloat().getCentre(); g.fillEllipse(c.x-1.3f,c.y-1.3f,2.6f,2.6f);
                }
                else textAt(g,juce::String(values[r]),cell,colour(palette,text).withAlpha(lit?1.f:.5f),stepValueFontSize,true);
                if(i==playing) {g.setColour(colour(palette,playheadCursor)); g.drawRoundedRectangle(cell.toFloat().reduced(.5f),2,1);}
            }
        }
        const char* const actionNames[]={"GLIDE","VELOCITY","DURATION"};
        for(int row=0;row<3;++row)
        {
            textAt(g,actionNames[row],{798,y+actionY[row]-18,110,16},colour(palette,role),10,true);
            boxAt(g,seqActionBounds(row,false).translated(0,index*seqGap),palette,"RAND");
            boxAt(g,seqActionBounds(row,true).translated(0,index*seqGap),palette,"RESET");
        }
        boxAt(g,seqResetAllBounds().translated(0,index*seqGap),palette,"RESET ALL");
    }
    template<class Visitor> void visitMidiTargets(juce::Point<int> pos,Visitor&& visit) const
    {
        const auto add=[&](const juce::String& id,Rect bounds,bool hit,bool circle=false){visit(id,bounds, circle,hit);};
        add(SamplerAudioProcessor::masterVolumeID,{726,17,101,31},masterHit(pos));
        if(sequencers)
        {
            for(int i=0;i<2;++i)
            {
                const auto local=sequenceLocal(i,pos); const int dy=i*seqGap;
                add(SamplerAudioProcessor::sequenceControlID(i,0),seqOnLed().getUnion(visibleText(seqTitleLabel(),"SEQ "+juce::String(i+1),13,true,true)).translated(0,dy),seqOnHit(i,local));
                add(SamplerAudioProcessor::sequenceControlID(i,1),syncLed(seqSyncLabel()).getUnion(seqSyncLabel()).translated(0,dy),seqSyncHit(local));
                add(SamplerAudioProcessor::sequenceControlID(i,2),seqRateBounds().translated(0,dy).withTrimmedTop(14).withTrimmedBottom(14).withSizeKeepingCentre(38,38),seqRateHit(i,local),true);
                add(SamplerAudioProcessor::sequenceControlID(i,3),seqLengthBounds().translated(0,dy).expanded(0,4),seqLengthHit(i,local));
                for(int step=0;step<samplerSequence::stepCount;++step) for(int lane=0;lane<samplerSequence::laneCount;++lane)
                {
                    const auto cell=seqCell(step,lane).translated(0,dy);
                    add(SamplerAudioProcessor::sequenceStepID(i,step,lane),cell,cell.contains(pos));
                }
            }
            return;
        }
        for(int i=0;i<3;++i)
        {
            const auto origin=controlOrigin(i); const auto local=pos-origin;
            const auto parameter=[&](const char* id,Rect bounds,bool hit,bool circle=false){add(SamplerAudioProcessor::parameterID(i,id),bounds.translated(origin.x,origin.y),hit,circle);};
            const auto dial=[&](int c){const auto b=controlBounds(i,c); auto body=b.withTrimmedTop(14).withTrimmedBottom(14); const int d=juce::roundToInt(2*dialRadius(body)); body=body.withSizeKeepingCentre(d,d); parameter(controlID(i,c),body,dialHit(b,local,controlTitle(i,c),controlReadout(i,c)),true);};
            if(i==2)
            {
                for(int j=0;j<5;++j) dial(j==1 && paramValue(2,"sync")>.5f?5:j);
                parameter("enabled",delayEnableHit(),delayToggleAt(local)==6);
                parameter("sync",syncLed(delaySyncLabel()).getUnion(delaySyncLabel()),delayToggleAt(local)==7); continue;
            }
            for(int c=0;c<SamplerAudioProcessor::layerDialControlCount;++c) if(c!=4) dial(activeLayerDial(i,c));
            for(int c=15;c<=16;++c) parameter(controlID(i,c),modSyncLed(c),modSyncLed(c).contains(local));
            for(int c=13;c<15;++c) parameter(controlID(i,c),phaseBounds(c),phaseBounds(c).contains(local));
            parameter("filter",filterBounds(i,1).getUnion(filterBounds(i,3)),filterAt(i,local)>0);
            parameter("loop",{237,7,59,21},Rect(237,7,59,21).contains(local));
            parameter("mode",{302,7,67,21},Rect(302,7,67,21).contains(local));
            parameter("solo",soloBounds(),soloBounds().contains(local));
            for(int field=0;field<7;++field)
            {
                // Boundary parameters exist even before a sample is loaded. Allow
                // learning their visible readouts independently of sample/LOOP state.
                if(field==6 && !previews[i].loaded) continue; // XFADE unchanged
                const int x=8+62*field;
                const auto b=visibleText({x,243,62,15},editName(field),10,true).getUnion(visibleText({x,259,62,15},editValue(i,field),valueFontSize,true));
                const bool markerHit=field>=2 && field<6 && previews[i].loaded && markerAt(i,local)==field-2;
                parameter(field==0?"root":field==1?"tune":markerID(field-2),b,editHit(i,field,local) || markerHit);
            }
        }
    }
    void drawMidiTargets(juce::Graphics& g)
    {
        const auto armed=processor.armedMidi();
        visitMidiTargets({-100,-100},[&](const juce::String& id,Rect bounds,bool circle,bool)
        {
            const auto ink=colour(palette,id==armed?learnArmed:learnOutline);
            g.setColour(ink); const auto b=bounds.toFloat().reduced(.5f);
            if(circle) g.drawEllipse(b,1.3f); else g.drawRoundedRectangle(b,2,1);
            const auto cc=processor.midiCC(id);
            if(cc>=0)
            {
                const int badgeWidth=std::min(22,bounds.getWidth());
                const Rect badge(bounds.getCentreX()-badgeWidth/2,bounds.getBottom()-6,badgeWidth,12);
                g.setColour(ink); g.fillRoundedRectangle(badge.toFloat(),2);
                textAt(g,juce::String(cc),badge,colour(palette,inset),9,true);
            }
        });
    }
    bool learnMode=false,masterDragging=false;
    float masterDragOrigin=0.f,lastMaster=-1.f;
    int masterDragX=0;
    unsigned lastMidiRevision=0;
    int delayWheelDir=0, divisionWheelField=-1;
    juce::uint32 delayWheelTime=0;
    int pitchWheelField=-1,pitchWheelDir=0;
    juce::uint32 pitchWheelTime=0;
    juce::Point<int> lastVelocityPos;
    juce::RangedAudioParameter* seqDragParam=nullptr;
    int seqDragLayer=0,seqDragLane=-1,seqDragStep=-1,seqWheelDir=0,seqRateOrigin=samplerSequence::defaultRate,seqRateDragY=0;
    int seqWheelLayer=-1;
    juce::uint32 seqWheelTime=0;
    SamplerAudioProcessor& processor;
    std::function<void(int)> zoomCallback;
    Palette palette;
    bool sequencers=false;
    juce::String help="SAMPLE | Load a sample into either player, then play MIDI notes.";
    std::array<samplerAudio::Preview,2> previews;
    std::array<std::array<float,29>,2> pitchValues {};
    std::array<float,SamplerAudioProcessor::delayControlCount> delayValues {};
    std::array<samplerAudio::WaveViewport,2> views {};
    std::array<std::array<juce::Range<float>,426>,2> waveColumns {};
    std::array<bool,2> snap {{true,true}};
    int dragLayer=-1,dragMarker=-1,panLayer=-1,dragX=0,dragControl=-1,dragY=0;
    bool dragFromWaveform=false;
    int numberLayer=-1,numberControl=-1; bool numberBoundary=false;
    juce::TextEditor numberEntry;
    double dragOrigin=0.0;
    std::array<float,2> playheads {{-1.0f,-1.0f}};
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::AlertWindow> overwriteWindow;
    std::optional<samplerSequence::Pattern> copiedPattern;
    juce::File copiedPreset;
    bool closing=false;
    juce::Image logo;
    Rect logoHit {10,5,135,43};
    bool themeMenuOpen=false, zoomMenuOpen=false;
    ThemeLook look, zoomLook{true};
    HeaderButton logoButton, seqButton, settingsButton;
    ThemeWindow theme;
    PresetBrowser presetBrowser;
    ChildHelpListener childHelp {*this};
};

SamplerAudioProcessorEditor::SamplerAudioProcessorEditor(SamplerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    canvas=std::make_unique<Canvas>(p,[this](int z){ applyZoom(z); });
    addAndMakeVisible(*canvas);
    const int initialZoom=processor.getInterface().zoom;
    setResizable(true,true);
    if(auto* resizeConstraint=getConstrainer()) resizeConstraint->setFixedAspectRatio(static_cast<double>(Canvas::width)/Canvas::height);
    setResizeLimits(juce::roundToInt(Canvas::width*.75),juce::roundToInt(Canvas::height*.75),Canvas::width*3,Canvas::height*3);
    applyZoom(initialZoom);
    zoomReady=true;
    startTimerHz(15);
}
SamplerAudioProcessorEditor::~SamplerAudioProcessorEditor() { stopTimer(); canvas.reset(); }
void SamplerAudioProcessorEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(processor.getInterface().colours[samplerTheme::background])); }
void SamplerAudioProcessorEditor::resized()
{
    if (!canvas) return;
    canvas->setTransform(juce::AffineTransform()); canvas->setBounds(0,0,Canvas::width,Canvas::height);
    const auto scale=juce::jmin(static_cast<float>(getWidth())/Canvas::width,static_cast<float>(getHeight())/Canvas::height);
    canvas->setTransform(juce::AffineTransform::scale(scale).translated((getWidth()-Canvas::width*scale)*.5f,(getHeight()-Canvas::height*scale)*.5f));
    canvas->setThemeZoom(scale);
    if(zoomReady && !applyingZoom && scale>0.f)
    {
        const int next=samplerTheme::validZoom(juce::roundToInt(scale*100.f));
        if(next!=currentZoom) {currentZoom=next; processor.setZoom(next);}
    }
}
void SamplerAudioProcessorEditor::applyZoom(int z)
{
    juce::ScopedValueSetter<bool> guard(applyingZoom,true);
    currentZoom=samplerTheme::validZoom(z); processor.setZoom(currentZoom);
    setSize(juce::roundToInt(Canvas::width*currentZoom/100.0),juce::roundToInt(Canvas::height*currentZoom/100.0));
}
void SamplerAudioProcessorEditor::timerCallback()
{
    const int z=processor.getInterface().zoom;
    if(z!=currentZoom) applyZoom(z);
    canvas->refresh();
}
