#pragma once

// The library (1.89.1): the folders the app's file menus list -- .nam captures and .wav IRs -- and the files in
// them. Every capture and IR menu (AMPS, PEDAL 1/2, TUBE LAB 2's LOAD CAPTURE, CAB IRs, CAB LAB, SPEAKER LAB,
// CAB 2/3, PACK) reads the same lists, so a folder added in one menu shows in all of them.
// * Folders are saved in ui.ini (lib_nam= / lib_wav= lines, "1|" or "0|" for whether sub-folders are included).
//   With none saved, the defaults are the Griffin Amplification folder on the Desktop's library folders that exist.
// * Files are scanned once per kind, on first use, and kept: a relayout (resize, theme, NEST) doesn't rescan.
//   Rescan() (the menus' "Rescan folders") and any folder change do.
// UI thread only.

#include <algorithm>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
  #include <shlobj.h>
#endif

#include "IControls.h"

namespace griffinlib
{
// A path as UTF-8 text (C++20's u8string is char8_t).
inline std::string U8(const std::filesystem::path& p)
{
  const auto s = p.u8string();
  return std::string(s.begin(), s.end());
}

enum Kind
{
  kCaptures = 0, // .nam
  kIRs, // .wav
  kNumKinds
};

struct Folder
{
  std::string path;
  bool recursive = true; // Include sub-folders
};

class Library
{
public:
  // The file extension a kind lists (no dot) and its ui.ini key.
  static const char* Ext(Kind k) { return k == kCaptures ? "nam" : "wav"; }
  static const char* PrefKey(Kind k) { return k == kCaptures ? "lib_nam" : "lib_wav"; }

  const std::vector<Folder>& Folders(Kind k)
  {
    _EnsureFolders();
    return mFolders[k];
  }

  // The kind's files (full paths), each folder's sorted, folders in order; scanned on first call.
  const std::vector<std::string>& Files(Kind k)
  {
    _EnsureFolders();
    if (!mScanned[k])
      _Scan(k);
    return mFiles[k];
  }

  // How many of Files(k) each folder has (Folders(k) order): the files come grouped by folder.
  const std::vector<size_t>& FileCounts(Kind k)
  {
    Files(k);
    return mCounts[k];
  }

  // Bumped whenever the folders or files change, so a menu knows to rebuild.
  unsigned Generation() const { return mGeneration; }

  void Rescan()
  {
    for (int k = 0; k < kNumKinds; k++)
      mScanned[k] = false;
    mGeneration++;
  }

  // Adds a folder (with its sub-folders) if it isn't listed already. Returns whether the list changed; the
  // caller saves the prefs.
  bool AddFolder(Kind k, const std::string& path)
  {
    _EnsureFolders();
    if (path.empty())
      return false;
    for (const Folder& f : mFolders[k])
      if (_Same(f.path, path))
        return false;
    mFolders[k].push_back({path, true});
    mCustom[k] = true;
    mScanned[k] = false;
    mGeneration++;
    return true;
  }

  void RemoveFolder(Kind k, size_t index)
  {
    _EnsureFolders();
    if (index >= mFolders[k].size())
      return;
    mFolders[k].erase(mFolders[k].begin() + index);
    mCustom[k] = true;
    mScanned[k] = false;
    mGeneration++;
  }

  // ui.ini: offers one line; true if it was a library line. The first saved line of a kind replaces its defaults.
  bool ReadPref(const std::string& key, const std::string& value)
  {
    for (int k = 0; k < kNumKinds; k++)
      if (key == PrefKey((Kind)k))
      {
        if (!mCustom[k])
          mFolders[k].clear();
        mCustom[k] = true;
        const bool hasFlag = value.size() > 2 && value[1] == '|';
        if (hasFlag || !value.empty())
          mFolders[k].push_back({hasFlag ? value.substr(2) : value, !hasFlag || value[0] == '1'});
        mHaveFolders[k] = true;
        return true;
      }
    return false;
  }

  // ui.ini: the kinds whose folders were changed from the defaults (an empty "lib_x=" keeps an emptied list).
  template <class Stream>
  void WritePrefs(Stream& out)
  {
    for (int k = 0; k < kNumKinds; k++)
    {
      if (!mCustom[k])
        continue;
      if (mFolders[k].empty())
        out << PrefKey((Kind)k) << "=\n";
      for (const Folder& f : mFolders[k])
        out << PrefKey((Kind)k) << "=" << (f.recursive ? "1|" : "0|") << f.path << "\n";
    }
  }

  // The Desktop's Griffin Amplification folder (where the app's own downloads and captures live), with a
  // trailing backslash; empty if there's no Desktop.
  static std::string HomeDir()
  {
#ifdef _WIN32
    PWSTR desk = nullptr;
    std::string out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &desk)))
    {
      out = U8(std::filesystem::path(desk)) + "\\Griffin Amplification\\";
      CoTaskMemFree(desk);
    }
    return out;
#else
    return std::string();
#endif
  }

private:
  static bool _Same(const std::string& a, const std::string& b)
  {
    std::error_code ec;
    return std::filesystem::equivalent(std::filesystem::u8path(a), std::filesystem::u8path(b), ec) || a == b;
  }

  // The defaults (what earlier versions listed), for the kinds ui.ini didn't set.
  void _EnsureFolders()
  {
    if (mDefaultsDone)
      return;
    mDefaultsDone = true;
    const std::string home = HomeDir();
    if (home.empty())
      return;
    struct D
    {
      Kind kind;
      const char* sub;
      bool recursive;
    };
    const D defaults[] = {{kCaptures, "IRs and Amp Profiles (copied)", true},
                          {kCaptures, "tone", true},
                          {kIRs, "tone", false},
                          {kIRs, "IRs and Amp Profiles (copied)\\Griffin tone folder captures", false}};
    for (const D& d : defaults)
      if (!mHaveFolders[d.kind])
        mFolders[d.kind].push_back({home + d.sub, d.recursive});
  }

  void _Scan(Kind k)
  {
    namespace fs = std::filesystem;
    mFiles[k].clear();
    mCounts[k].clear();
    const std::string ext = std::string(".") + Ext(k);
    auto matches = [&](const fs::path& p) {
      std::string e = U8(p.extension());
      std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return (char)std::tolower(c); });
      return e == ext;
    };
    for (const Folder& f : mFolders[k])
    {
      std::vector<std::string> found;
      std::error_code ec;
      const fs::path root = fs::u8path(f.path);
      if (!fs::is_directory(root, ec))
      {
        mCounts[k].push_back(0);
        continue;
      }
      if (f.recursive)
      {
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec))
          if (it->is_regular_file(ec) && matches(it->path()))
            found.push_back(U8(it->path()));
      }
      else
      {
        for (fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec))
          if (it->is_regular_file(ec) && matches(it->path()))
            found.push_back(U8(it->path()));
      }
      std::sort(found.begin(), found.end(), [](const std::string& a, const std::string& b) {
        return _wcsicmp(fs::u8path(a).wstring().c_str(), fs::u8path(b).wstring().c_str()) < 0;
      });
      mFiles[k].insert(mFiles[k].end(), found.begin(), found.end());
      mCounts[k].push_back(found.size());
    }
    mScanned[k] = true;
  }

  std::vector<Folder> mFolders[kNumKinds];
  std::vector<std::string> mFiles[kNumKinds];
  std::vector<size_t> mCounts[kNumKinds];
  bool mScanned[kNumKinds] = {};
  bool mCustom[kNumKinds] = {}; // Set from ui.ini or changed: written back
  bool mHaveFolders[kNumKinds] = {}; // ui.ini had lines for it
  bool mDefaultsDone = false;
  unsigned mGeneration = 1;
};

// A library menu button (replaces the folder-list browser, 1.89.1). Click: a menu of the kind's files, by folder
// and sub-folder, under Browse... (the system file dialog), Add folder..., Remove folder and Rescan folders.
// Picking a file calls onFile(path). The label is the caption, with the file count when showCount.
class LibraryButtonControl : public iplug::igraphics::IVButtonControl
{
public:
  LibraryButtonControl(const iplug::igraphics::IRECT& bounds, Library* lib, Kind kind, const char* caption,
                       bool showCount, std::function<void(const std::string&)> onFile,
                       std::function<void()> onFoldersChanged, const iplug::igraphics::IVStyle& style)
  : IVButtonControl(bounds, nullptr, caption, style, true, false)
  , mLib(lib)
  , mKind(kind)
  , mCaption(caption)
  , mShowCount(showCount)
  , mOnFile(std::move(onFile))
  , mOnFoldersChanged(std::move(onFoldersChanged))
  {
    SetActionFunction([this](IControl*) { _Open(); });
  }

  void OnAttached() override
  {
    IVButtonControl::OnAttached();
    _UpdateLabel();
  }

  void OnPopupMenuSelection(iplug::igraphics::IPopupMenu* pMenu, int) override
  {
    if (!pMenu)
      return;
    auto* item = pMenu->GetChosenItem();
    if (!item)
      return;
    const int tag = item->GetTag();
    if (tag >= 0 && tag < (int)mPaths.size())
    {
      mOnFile(mPaths[tag]);
      return;
    }
    if (tag == kBrowse)
    {
      WDL_String file, dir;
      GetUI()->PromptForFile(file, dir, iplug::igraphics::EFileAction::Open, Library::Ext(mKind));
      if (file.GetLength())
        mOnFile(file.Get());
    }
    else if (tag == kAddFolder)
    {
      WDL_String dir;
      GetUI()->PromptForDirectory(dir);
      if (dir.GetLength() && mLib->AddFolder(mKind, dir.Get()))
        _FoldersChanged();
    }
    else if (tag == kRescan)
    {
      mLib->Rescan();
      _UpdateLabel();
    }
    else if (tag <= kRemoveFirst)
    {
      mLib->RemoveFolder(mKind, (size_t)(kRemoveFirst - tag));
      _FoldersChanged();
    }
  }

private:
  // Tags: files are 0.. (an index into mPaths); the commands are negative.
  static constexpr int kBrowse = -2, kAddFolder = -3, kRescan = -4, kRemoveFirst = -100;

  void _FoldersChanged()
  {
    _UpdateLabel();
    if (mOnFoldersChanged)
      mOnFoldersChanged();
  }

  void _UpdateLabel()
  {
    std::string s = mCaption;
    if (mShowCount)
      s += " (" + std::to_string(mLib->Files(mKind).size()) + ")";
    SetLabelStr(s.c_str());
  }

  void _Open()
  {
    using namespace iplug::igraphics;
    namespace fs = std::filesystem;
    if (mBuiltGeneration != mLib->Generation())
    {
      mBuiltGeneration = mLib->Generation();
      _UpdateLabel();
    }
    mMenu.Clear();
    mPaths = mLib->Files(mKind);
    mMenu.AddItem(new IPopupMenu::Item(mKind == kCaptures ? "Browse for a capture..." : "Browse for an IR...",
                                       IPopupMenu::Item::kNoFlags, kBrowse));
    mMenu.AddItem(new IPopupMenu::Item("Add a folder...", IPopupMenu::Item::kNoFlags, kAddFolder));
    const auto& folders = mLib->Folders(mKind);
    if (!folders.empty())
    {
      auto* remove = new IPopupMenu();
      for (size_t i = 0; i < folders.size(); i++)
        remove->AddItem(new IPopupMenu::Item(folders[i].path.c_str(), IPopupMenu::Item::kNoFlags,
                                             kRemoveFirst - (int)i));
      mMenu.AddItem("Remove a folder", remove);
    }
    mMenu.AddItem(new IPopupMenu::Item("Rescan folders", IPopupMenu::Item::kNoFlags, kRescan));
    mMenu.AddSeparator();
    if (mPaths.empty())
      mMenu.AddItem(new IPopupMenu::Item(mKind == kCaptures ? "(no .nam captures in the folders)"
                                                            : "(no .wav IRs in the folders)",
                                         IPopupMenu::Item::kDisabled));
    // One submenu per folder, then per sub-folder, files by name. mPaths is grouped by folder, in folder order.
    const auto& counts = mLib->FileCounts(mKind);
    size_t i = 0;
    for (size_t fi = 0; fi < folders.size() && fi < counts.size(); fi++)
    {
      const Folder& f = folders[fi];
      const fs::path root = fs::u8path(f.path);
      IPopupMenu* top = nullptr;
      for (const size_t end = i + counts[fi]; i < end && i < mPaths.size(); i++)
      {
        const fs::path p = fs::u8path(mPaths[i]);
        std::error_code ec;
        fs::path rel = fs::relative(p, root, ec);
        if (ec || rel.empty())
          rel = p.filename();
        if (!top)
        {
          top = new IPopupMenu();
          const std::string name = U8(root.filename());
          mMenu.AddItem(name.empty() ? f.path.c_str() : name.c_str(), top);
        }
        IPopupMenu* menu = top;
        for (auto it = rel.begin(); std::next(it) != rel.end(); ++it)
          menu = _Sub(menu, U8(*it));
        menu->AddItem(new IPopupMenu::Item(U8(p.stem()).c_str(), IPopupMenu::Item::kNoFlags, (int)i));
      }
    }
    GetUI()->CreatePopupMenu(*this, mMenu, mRECT);
  }

  // The submenu called name in menu (made if it isn't there yet).
  static iplug::igraphics::IPopupMenu* _Sub(iplug::igraphics::IPopupMenu* menu, const std::string& name)
  {
    using namespace iplug::igraphics;
    for (int k = 0; k < menu->NItems(); k++)
    {
      auto* item = menu->GetItem(k);
      if (item->GetSubmenu() && name == item->GetText())
        return item->GetSubmenu();
    }
    auto* sub = new IPopupMenu();
    menu->AddItem(name.c_str(), sub);
    return sub;
  }

  Library* mLib;
  Kind mKind;
  std::string mCaption;
  bool mShowCount;
  std::function<void(const std::string&)> mOnFile;
  std::function<void()> mOnFoldersChanged;
  iplug::igraphics::IPopupMenu mMenu;
  std::vector<std::string> mPaths;
  unsigned mBuiltGeneration = 0;
};
} // namespace griffinlib
