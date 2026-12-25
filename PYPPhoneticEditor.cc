/* vim:set et ts=4 sts=4:
 *
 * ibus-libpinyin - Intelligent Pinyin engine based on libpinyin for IBus
 *
 * Copyright (c) 2011 Peng Wu <alexepico@gmail.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "PYPPhoneticEditor.h"
#include <assert.h>
#include "PYConfig.h"
#include "PYPinyinProperties.h"

// Personal Pinyin, 2026-12-25. Exact matches only. Never expand private prefixes.
#include <algorithm>
#include <fstream>
#include <sstream>
#include <unordered_map>
struct LocalChoice { std::string word; unsigned weight; };
struct LocalRank {
    std::unordered_map<std::string,std::vector<LocalChoice>> terms;
    std::unordered_map<std::string,std::vector<std::string>> pins;
    std::unordered_map<std::string,std::vector<LocalChoice>> shortCodes;
    std::unordered_map<std::string,std::vector<LocalChoice>> initials;
    LocalRank() {
        auto dir=std::string(g_get_user_config_dir())+"/personal-pinyin/";
        std::ifstream data(dir+"personal.tsv");
        std::string key,word,line;
        unsigned weight;
        while(data>>key>>word>>weight) {
            if(!key.empty() && g_utf8_validate(word.c_str(), -1, nullptr) &&
               g_utf8_strlen(word.c_str(),-1)==1)
                initials[key.substr(0,1)].push_back({word,weight});
            auto &group=terms[key];
            group.push_back({word,weight});
        }
        std::ifstream abbr(dir+"abbr.tsv");
        while(abbr>>key>>word>>weight)
            shortCodes[key].push_back({word,weight});
        for(auto *table : {&initials,&shortCodes,&terms})
            for(auto &entry:*table)
                std::stable_sort(entry.second.begin(),entry.second.end(),
                    [](const LocalChoice &a,const LocalChoice &b){return a.weight>b.weight;});
        for(auto f:{"frequent.tsv","priority.tsv","pins.tsv"}) {
            std::ifstream file(dir+f);
            while(std::getline(file,line)) {
                std::istringstream row(line);
                if(!(row>>key) || key[0]=='#') continue;
                auto &group=pins[key];group.clear();
                while(row>>word) group.push_back(word);
            }
        }
    }
};
static void promotePersonal(std::string keys,std::vector<PY::EnhancedCandidate>& list) {
    if(keys.empty() || list.empty())return;
    static const LocalRank rank;
    keys.erase(std::remove(keys.begin(),keys.end(),'\''),keys.end());
    size_t pos=0;
    auto put=[&](const std::string& w) {
        auto i=std::find_if(list.begin(),list.end(),[&](const auto& e){return e.m_display_string==w;});
        if(i<list.begin()+pos)return;
        if(i==list.end())list.insert(list.begin()+pos,{PY::CANDIDATE_PERSONAL,0,w});
        else std::rotate(list.begin()+pos,i,i+1);
        ++pos;
    };
    auto pin=rank.pins.find(keys);
    if(pin!=rank.pins.end())for(auto &w:pin->second)put(w);
    // Full syllables and initial-only input have independent histories.
    auto group=rank.terms.find(keys);
    auto abbr=rank.shortCodes.find(keys);
    if(abbr!=rank.shortCodes.end() && (keys.size()==1 || group==rank.terms.end())) {
        for(const auto& choice:abbr->second) {
            if(pos>=3 || choice.weight<3)break;
            put(choice.word);
        }
    }
    if(keys.size()==1) {
        auto first=rank.initials.find(keys);
        if(first!=rank.initials.end())
            for(const auto& choice:first->second) {
                if(pos>=5)break;
                put(choice.word);
            }
        return;
    }
    if(group==rank.terms.end())return;
    for(auto &c:group->second) {
        if(pos>=4)break;
        // Leave space for the sentence model and newly learned choices.
        size_t floor=c.weight>=10 ? 0 : c.weight>=3 ? 1 : 2;
        pos=std::min(list.size(),std::max(pos,floor));
        put(c.word);
    }
}
#include <ctime>
static std::string clockPhrase(unsigned code) {
    gint64 us=g_get_real_time();
    if(code==1)return std::to_string(us/1000000);
    if(code==2)return std::to_string(us/1000);
    std::time_t now=us/1000000;std::tm tm{};
    localtime_r(&now,&tm);
    if(code==5 || code==6) {
        tm.tm_hour=12;tm.tm_mday+=(code==5?1:-1);tm.tm_isdst=-1;
        std::mktime(&tm);
    }
    if(code==4) return std::string("星期")+std::vector<std::string>{"日","一","二","三","四","五","六"}[tm.tm_wday];
    char buf[80];
    const char* fmt=code==0?"%Y-%m-%d %H:%M:%S":code==7?"%H:%M:%S":code==8?"%Y年%m月%d日":code==9?"%Y%m%d_%H%M%S":"%Y-%m-%d";
    std::strftime(buf,sizeof buf,fmt,&tm);return buf;
}
static void quickTime(const std::string& key,std::vector<PY::EnhancedCandidate>& list) {
    static const std::unordered_map<std::string,std::vector<unsigned>> codes={
      {"sj",{0,1,7}},{"rq",{3,8}},{"xq",{4}},{"sjc",{1,2,0}},{"hms",{7}},
      {"jtrq",{3,8}},{"mtrq",{5}},{"ztrq",{6}},{"wjsj",{9}}};
    auto it=codes.find(key); if(it==codes.end())return;
    for(auto j=it->second.rbegin();j!=it->second.rend();++j)
        list.insert(list.begin(),{PY::CANDIDATE_CLOCK,*j,clockPhrase(*j)});
}

using namespace PY;

/* init static members */
PhoneticEditor::PhoneticEditor (PinyinProperties &props,
                                Config &config)
    : Editor (props, config),
    m_pinyin_len (0),
    m_lookup_table (m_config.pageSize ()),
    m_libpinyin_candidates (this),
#ifdef IBUS_BUILD_LUA_EXTENSION
    m_lua_trigger_candidates (this),
    m_lua_converter_candidates (this),
#endif
    m_emoji_candidates (this),
#ifdef ENABLE_CLOUD_INPUT_MODE
    m_cloud_candidates(this),
#endif
#ifdef IBUS_BUILD_ENGLISH_INPUT_MODE
    m_english_candidates (this),
#endif
    m_traditional_candidates (this, config)
{
}

PhoneticEditor::~PhoneticEditor (){
}

#ifdef IBUS_BUILD_LUA_EXTENSION
gboolean
PhoneticEditor::setLuaPlugin (IBusEnginePlugin *plugin)
{
    m_lua_trigger_candidates.setLuaPlugin (plugin);
    m_lua_converter_candidates.setLuaPlugin (plugin);
    return TRUE;
}
#endif

gboolean
PhoneticEditor::processSpace (guint keyval, guint keycode,
                              guint modifiers)
{
    if (!m_text)
        return FALSE;
    if (cmshm_filter (modifiers) != 0)
        return TRUE;

    if (m_lookup_table.size () != 0) {
        selectCandidate (m_lookup_table.cursorPos ());
        update ();
    }
    else {
        commit ();
    }

    return TRUE;
}

gboolean
PhoneticEditor::processFunctionKey (guint keyval, guint keycode, guint modifiers)
{
    if (m_text.empty ())
        return FALSE;

    /* ignore numlock */
    modifiers = cmshm_filter (modifiers);

    if (modifiers != 0 && modifiers != IBUS_CONTROL_MASK)
        return TRUE;

    /* process some cursor control keys */
    if (modifiers == 0) {  /* no modifiers. */
        switch (keyval) {
        case IBUS_Return:
        case IBUS_KP_Enter: {
            Text text (m_text.c_str ());
            commitText (text);
            reset ();
            return TRUE;
        }

        case IBUS_BackSpace:
            removeCharBefore ();
            return TRUE;

        case IBUS_Delete:
        case IBUS_KP_Delete:
            removeCharAfter ();
            return TRUE;

        case IBUS_Left:
        case IBUS_KP_Left:
            moveCursorLeft ();
            return TRUE;

        case IBUS_Right:
        case IBUS_KP_Right:
            moveCursorRight ();
            return TRUE;

        case IBUS_Home:
        case IBUS_KP_Home:
            moveCursorToBegin ();
            return TRUE;

        case IBUS_End:
        case IBUS_KP_End:
            moveCursorToEnd ();
            return TRUE;

        case IBUS_Up:
        case IBUS_KP_Up:
            cursorUp ();
            return TRUE;

        case IBUS_Down:
        case IBUS_KP_Down:
            cursorDown ();
            return TRUE;

        case IBUS_Page_Up:
        case IBUS_KP_Page_Up:
            pageUp ();
            return TRUE;

        case IBUS_Page_Down:
        case IBUS_KP_Page_Down:
        case IBUS_Tab:
            pageDown ();
            return TRUE;

        case IBUS_Escape:
            reset ();
            return TRUE;
        default:
            return FALSE;
        }
    } else { /* ctrl key pressed. */
        switch (keyval) {
        case IBUS_BackSpace:
            removeWordBefore ();
            return TRUE;

        case IBUS_Delete:
        case IBUS_KP_Delete:
            removeWordAfter ();
            return TRUE;

        case IBUS_Left:
        case IBUS_KP_Left:
            moveCursorLeftByWord ();
            return TRUE;

        case IBUS_Right:
        case IBUS_KP_Right:
            moveCursorRightByWord ();
            return TRUE;

        /* remove user phrase */
        case IBUS_D:
            {
                guint index = m_lookup_table.cursorPos ();
                if (index < m_candidates.size () &&
                    removeCandidateInternal (m_candidates[index])) {
                    updatePinyin ();
                    update ();
                }
                return TRUE;
            }
        default:
            return FALSE;
        }
    }
    return FALSE;
}

gboolean
PhoneticEditor::processKeyEvent (guint keyval, guint keycode, guint modifiers)
{
    if (modifiers & IBUS_MOD4_MASK)
        return FALSE;

    return FALSE;
}

void
PhoneticEditor::updateLookupTableFast (void)
{
    Editor::updateLookupTableFast (m_lookup_table, TRUE);
}

void
PhoneticEditor::updateLookupTable (void)
{
    m_lookup_table.clear ();

    updateCandidates ();
    fillLookupTable ();
    if (m_lookup_table.size()) {
        Editor::updateLookupTable (m_lookup_table, TRUE);
    } else {
        hideLookupTable ();
    }
}

gboolean
PhoneticEditor::updateCandidates (void)
{
    m_candidates.clear ();

    m_libpinyin_candidates.processCandidates (m_candidates);

    if (m_config.emojiCandidate ())
        m_emoji_candidates.processCandidates (m_candidates);

#ifdef IBUS_BUILD_LUA_EXTENSION
    m_lua_trigger_candidates.processCandidates (m_candidates);

    std::string converter = m_config.luaConverter ();

    if (!converter.empty ()) {
        m_lua_converter_candidates.setConverter (converter.c_str ());
        m_lua_converter_candidates.processCandidates (m_candidates);
    }
#endif

#ifdef ENABLE_CLOUD_INPUT_MODE
    /* keep me behind the other kinds of candidates which are inserted after n-gram candidates */
    if(m_config.enableCloudInput ())
        m_cloud_candidates.processCandidates (m_candidates);
#endif

    if (!m_props.modeSimp ())
        m_traditional_candidates.processCandidates (m_candidates);

#ifdef IBUS_BUILD_ENGLISH_INPUT_MODE
    if (m_config.englishCandidate ())
        m_english_candidates.processCandidates (m_candidates);
#endif
    // Rank after English completions so they cannot displace an exact local match.
    if (!getLookupCursor() && m_props.modeSimp()) promotePersonal(m_text.c_str(), m_candidates);
    if (!getLookupCursor()) quickTime(m_text.c_str(),m_candidates);

    return TRUE;
}

gboolean
PhoneticEditor::fillLookupTable (void)
{
    String word;
    for (guint i = 0; i < m_candidates.size (); i++) {
        EnhancedCandidate & candidate = m_candidates[i];
        word = candidate.m_display_string;

        Text text (word);

        /* show user candidate as blue. */
        if (CANDIDATE_USER == candidate.m_candidate_type)
            text.appendAttribute (IBUS_ATTR_TYPE_FOREGROUND, 0x000000ef, 0, -1);

        m_lookup_table.appendCandidate (text);
    }

    return TRUE;
}

void
PhoneticEditor::pageUp (void)
{
    if (G_LIKELY (m_lookup_table.pageUp ())) {
        updateLookupTableFast ();
        updatePreeditText ();
        updateAuxiliaryText ();
    }
}

void
PhoneticEditor::pageDown (void)
{
    if (G_LIKELY(m_lookup_table.pageDown ())) {
        updateLookupTableFast ();
        updatePreeditText ();
        updateAuxiliaryText ();
    }
}

void
PhoneticEditor::cursorUp (void)
{
    if (G_LIKELY (m_lookup_table.cursorUp ())) {
        updateLookupTableFast ();
        updatePreeditText ();
        updateAuxiliaryText ();
    }
}

void
PhoneticEditor::cursorDown (void)
{
    if (G_LIKELY (m_lookup_table.cursorDown ())) {
        updateLookupTableFast ();
        updatePreeditText ();
        updateAuxiliaryText ();
    }
}

void
PhoneticEditor::candidateClicked (guint index, guint button, guint state)
{
    selectCandidateInPage (index);
}

void
PhoneticEditor::reset (void)
{
    m_pinyin_len = 0;
    m_lookup_table.clear ();

    pinyin_reset (m_instance);

    Editor::reset ();
}

void
PhoneticEditor::update (void)
{
    guint lookup_cursor = getLookupCursor ();

    /* The lookup cursor is not moved here. */
    if (m_config.sortOption () & SORT_WITHOUT_SENTENCE_CANDIDATE)
        lookup_cursor = 0;

    pinyin_guess_candidates (m_instance, lookup_cursor,
                             m_config.sortOption ());

    updateLookupTable ();
    updatePreeditText ();
    updateAuxiliaryText ();
}

void
PhoneticEditor::updateAll (void)
{
    updatePinyin ();
    update ();
}

guint
PhoneticEditor::getPinyinCursor ()
{
    /* Translate cursor position to pinyin position. */
    size_t pinyin_cursor = 0;
    pinyin_get_pinyin_offset (m_instance, m_cursor, &pinyin_cursor);

    return pinyin_cursor;
}

guint
PhoneticEditor::getLookupCursor (void)
{
    guint lookup_cursor = getPinyinCursor ();

    /* show candidates when pinyin cursor is at end. */
    if (lookup_cursor == m_text.length ())
        lookup_cursor = 0;
    return lookup_cursor;
}

int
PhoneticEditor::selectCandidateInternal (EnhancedCandidate & candidate)
{
    switch (candidate.m_candidate_type) {
    case CANDIDATE_CLOCK: candidate.m_display_string=clockPhrase(candidate.m_candidate_id); return SELECT_CANDIDATE_DIRECT_COMMIT;
    case CANDIDATE_PERSONAL: return SELECT_CANDIDATE_DIRECT_COMMIT;
    case CANDIDATE_NBEST_MATCH:
    case CANDIDATE_LONGER:
    case CANDIDATE_LONGER_USER:
    case CANDIDATE_NORMAL:
    case CANDIDATE_USER:
        return m_libpinyin_candidates.selectCandidate (candidate);

    case CANDIDATE_TRADITIONAL_CHINESE:
        return m_traditional_candidates.selectCandidate (candidate);

#ifdef IBUS_BUILD_ENGLISH_INPUT_MODE
    case CANDIDATE_ENGLISH:
        return  m_english_candidates.selectCandidate (candidate);
#endif

#ifdef ENABLE_CLOUD_INPUT_MODE
    case CANDIDATE_CLOUD_INPUT:
        return m_cloud_candidates.selectCandidate (candidate);
#endif

#ifdef IBUS_BUILD_LUA_EXTENSION
    case CANDIDATE_LUA_TRIGGER:
        return m_lua_trigger_candidates.selectCandidate (candidate);

    case CANDIDATE_LUA_CONVERTER:
        return m_lua_converter_candidates.selectCandidate (candidate);
#endif

    case CANDIDATE_EMOJI:
        return m_emoji_candidates.selectCandidate (candidate);

    default:
        assert (FALSE);
    }
}

gboolean
PhoneticEditor::removeCandidateInternal (EnhancedCandidate & candidate)
{
    switch (candidate.m_candidate_type) {
    case CANDIDATE_CLOCK:
    case CANDIDATE_PERSONAL: return FALSE;
    case CANDIDATE_NBEST_MATCH:
    case CANDIDATE_LONGER:
    case CANDIDATE_LONGER_USER:
    case CANDIDATE_NORMAL:
    case CANDIDATE_USER:
        return m_libpinyin_candidates.removeCandidate (candidate);

    case CANDIDATE_TRADITIONAL_CHINESE:
        return m_traditional_candidates.removeCandidate (candidate);

#ifdef IBUS_BUILD_ENGLISH_INPUT_MODE
    case CANDIDATE_ENGLISH:
        return m_english_candidates.removeCandidate (candidate);
#endif

#ifdef IBUS_BUILD_LUA_EXTENSION
    case CANDIDATE_LUA_TRIGGER:
        return m_lua_trigger_candidates.removeCandidate (candidate);

    case CANDIDATE_LUA_CONVERTER:
        return m_lua_converter_candidates.removeCandidate (candidate);
#endif

    case CANDIDATE_EMOJI:
        return m_emoji_candidates.removeCandidate (candidate);

    default:
        assert (FALSE);
    }
}

#if 0
gboolean
PhoneticEditor::selectCandidate (guint i)
{
    guint len = 0;
    pinyin_get_n_candidate (m_instance, &len);

    if (G_UNLIKELY (i >= len))
        return FALSE;

    guint lookup_cursor = getLookupCursor ();

    lookup_candidate_t * candidate = NULL;
    pinyin_get_candidate (m_instance, i, &candidate);

    lookup_candidate_type_t type;
    pinyin_get_candidate_type (m_instance, candidate, &type);

    if (NBEST_MATCH_CANDIDATE == type) {
        /* as nbest match candidate starts from the beginning of user input. */
        pinyin_choose_candidate (m_instance, 0, candidate);
        guint8 index = 0;
        pinyin_get_candidate_nbest_index(m_instance, candidate, &index);
        commit (index);
        return TRUE;
    }

    lookup_cursor = pinyin_choose_candidate
        (m_instance, lookup_cursor, candidate);

    pinyin_guess_sentence (m_instance);

    if (lookup_cursor == m_text.length ()) {
        commit ();
        return TRUE;
    }

    PinyinKeyPos *pos = NULL;
    pinyin_get_pinyin_key_rest (m_instance, lookup_cursor, &pos);

    guint16 begin = 0;
    pinyin_get_pinyin_key_rest_positions (m_instance, pos, &begin, NULL);
    m_cursor = begin;

    update ();
    return TRUE;
}
#endif

gboolean
PhoneticEditor::selectCandidate (guint index)
{
    if (G_UNLIKELY (index >= m_candidates.size ()))
        return FALSE;

    EnhancedCandidate & candidate = m_candidates[index];
    int action = selectCandidateInternal (candidate);

    if (action & SELECT_CANDIDATE_COMMIT)
        commit (candidate.m_display_string.c_str ());

    if (action & SELECT_CANDIDATE_UPDATE)
        update ();

    if (action & SELECT_CANDIDATE_DIRECT_COMMIT)
        directCommit (candidate.m_display_string.c_str ());

    return TRUE;
}

gboolean
PhoneticEditor::selectCandidateInPage (guint i)
{
    guint page_size = m_lookup_table.pageSize ();
    guint cursor_pos = m_lookup_table.cursorPos ();

    if (G_UNLIKELY (i >= page_size))
        return FALSE;
    i += (cursor_pos / page_size) * page_size;

    return selectCandidate (i);
}

void
PhoneticEditor::directCommit (const gchar *str)
{
    if (G_UNLIKELY (m_text.empty ()))
        return;

    Text text (str);
    commitText (text);

    reset();
}

gboolean
PhoneticEditor::removeCharBefore (void)
{
    if (G_UNLIKELY (m_cursor == 0))
        return FALSE;

    m_cursor --;
    m_text.erase (m_cursor, 1);

    updatePinyin ();
    update ();

    return TRUE;
}

gboolean
PhoneticEditor::removeCharAfter (void)
{
    if (G_UNLIKELY (m_cursor == m_text.length ()))
        return FALSE;

    m_text.erase (m_cursor, 1);

    updatePinyin ();
    update ();

    return TRUE;
}

gboolean
PhoneticEditor::moveCursorLeft (void)
{
    if (G_UNLIKELY (m_cursor == 0))
        return FALSE;

    m_cursor --;
    update ();
    return TRUE;
}

gboolean
PhoneticEditor::moveCursorRight (void)
{
    if (G_UNLIKELY (m_cursor == m_text.length ()))
        return FALSE;

    m_cursor ++;
    update ();
    return TRUE;
}

gboolean
PhoneticEditor::moveCursorToBegin (void)
{
    if (G_UNLIKELY (m_cursor == 0))
        return FALSE;

    m_cursor = 0;
    update ();
    return TRUE;
}

gboolean
PhoneticEditor::moveCursorToEnd (void)
{
    if (G_UNLIKELY (m_cursor == m_text.length ()))
        return FALSE;

    m_cursor = m_text.length ();
    update ();
    return TRUE;
}


/* move cursor by word functions */

guint
PhoneticEditor::getCursorLeftByWord (void)
{
    size_t offset = 0;

    pinyin_get_pinyin_offset (m_instance, m_cursor, &offset);

    size_t cursor = 0;

    pinyin_get_left_pinyin_offset(m_instance, offset, &cursor);

    return cursor;
}

guint
PhoneticEditor::getCursorRightByWord (void)
{
    size_t offset = 0;

    pinyin_get_pinyin_offset (m_instance, m_cursor, &offset);

    size_t cursor = 0;

    pinyin_get_right_pinyin_offset(m_instance, offset, &cursor);

    return cursor;
}

gboolean
PhoneticEditor::removeWordBefore (void)
{
    if (G_UNLIKELY (m_cursor == 0))
        return FALSE;

    guint cursor = getCursorLeftByWord ();
    m_text.erase (cursor, m_cursor - cursor);
    m_cursor = cursor;
    updatePinyin ();
    update ();
    return TRUE;
}

gboolean
PhoneticEditor::removeWordAfter (void)
{
    if (G_UNLIKELY (m_cursor == m_text.length ()))
        return FALSE;

    guint cursor = getCursorRightByWord ();
    m_text.erase (m_cursor, cursor - m_cursor);
    updatePinyin ();
    update ();
    return TRUE;
}

gboolean
PhoneticEditor::moveCursorLeftByWord (void)
{
    if (G_UNLIKELY (m_cursor == 0))
        return FALSE;

    guint cursor = getCursorLeftByWord ();

    m_cursor = cursor;
    update ();
    return TRUE;
}

gboolean
PhoneticEditor::moveCursorRightByWord (void)
{
    if (G_UNLIKELY (m_cursor == m_text.length ()))
        return FALSE;

    guint cursor = getCursorRightByWord ();

    m_cursor = cursor;
    update ();
    return TRUE;
}
