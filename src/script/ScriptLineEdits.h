#ifndef _SCRIPT_LINE_EDITS_H_
#define _SCRIPT_LINE_EDITS_H_

#include <landstalker/main/ScriptData.h>
#include <landstalker/script/ScriptFunctionTable.h>
#include <unordered_set>
#include <variant>

namespace ScriptLineEdits
{
namespace detail
{
// Script IDs are absolute line numbers. Only visit typed references: jump
// labels, table slots, string IDs and action offsets have separate meanings.
class ShiftReferences
{
public:
	ShiftReferences(std::size_t first, std::size_t old_size, bool inserting)
		: m_first(first), m_old_size(old_size), m_inserting(inserting) {}

	void Apply(Landstalker::ScriptData& data)
	{
		if (!data.HasTables())
		{
			return;
		}
		if (auto table = data.GetCharTable())
			for (auto& slot : *table) ShiftSlot(slot);
		if (auto table = data.GetCutsceneTable())
			for (auto& slot : *table) ShiftSlot(slot);
		if (auto table = data.GetShopTable())
			for (auto& shop : *table)
				for (auto& slot : shop.actions) ShiftSlot(slot);
		if (auto table = data.GetItemTable())
			for (auto& item : *table)
				for (auto& slot : item.actions) ShiftSlot(slot);

		for (const auto& table : { data.GetCharFuncs(), data.GetCutsceneFuncs(),
			data.GetShopFuncs(), data.GetItemFuncs(), data.GetProgressFlagsFuncs() })
		{
			if (!table) continue;
			for (const auto& name : table->GetFunctionNames())
			{
				VisitFunction(table->GetMapping(name));
			}
		}
	}

private:
	template<class Id>
	void Shift(Id& id) const
	{
		if (id >= m_first && id < m_old_size)
		{
			if (m_inserting) ++id;
			else --id;
		}
	}

	void ShiftSlot(Landstalker::ScriptTable::Action& slot) const
	{
		if (auto* id = std::get_if<uint16_t>(&slot)) Shift(*id);
	}

	void VisitAction(Landstalker::Statements::Action& action)
	{
		if (auto* id = std::get_if<Landstalker::AsmFile::ScriptId>(&action.action))
			Shift(id->script_id);
		else if (auto* nested = std::get_if<std::shared_ptr<Landstalker::ScriptFunction>>(&action.action))
			VisitFunction(nested->get());
	}

	void VisitFunction(Landstalker::ScriptFunction* function)
	{
		using namespace Landstalker::Statements;
		if (!function || !function->statements || !m_visited.insert(function).second) return;
		for (auto& statement : *function->statements)
		{
			std::visit([this](auto& value)
			{
				using T = std::decay_t<decltype(value)>;
				if constexpr (std::is_same_v<T, Action>)
					VisitAction(value);
				else if constexpr (std::is_same_v<T, ActionTable>)
				{
					for (auto& action : value.actions) VisitAction(action);
				}
				else if constexpr (std::is_same_v<T, ProgressList>)
				{
					for (auto& pair : value.progress) VisitAction(pair.second);
				}
				else if constexpr (std::is_same_v<T, DisplayPrice>)
				{
					for (auto& action : value.display_price) VisitAction(action);
				}
				else if constexpr (std::is_same_v<T, YesNoPrompt>)
				{
					VisitAction(value.prompt);
					VisitAction(value.on_yes);
					VisitAction(value.on_no);
				}
				else if constexpr (std::is_same_v<T, SetFlagOnTalk> || std::is_same_v<T, IsFlagSet>)
				{
					VisitAction(value.on_set);
					VisitAction(value.on_clear);
				}
				else if constexpr (std::is_same_v<T, ShopInteraction>)
				{
					VisitAction(value.on_sale_prompt);
					VisitAction(value.on_sale_confirm);
					VisitAction(value.on_no_money);
					VisitAction(value.on_sale_decline);
				}
				else if constexpr (std::is_same_v<T, ChurchInteraction>)
				{
					VisitAction(value.script_normal_priest);
					VisitAction(value.script_skeleton_priest);
				}
			}, statement);
		}
	}

	std::size_t m_first;
	std::size_t m_old_size;
	bool m_inserting;
	std::unordered_set<Landstalker::ScriptFunction*> m_visited;
};
}

inline void Insert(Landstalker::ScriptData& data, std::size_t line,
	Landstalker::ScriptTableEntryType type, bool prepend_to_segment)
{
	auto script = data.GetScript();
	const auto count = script->GetScriptLineCount();
	script->AddScriptLineBefore(line, Landstalker::ScriptTableEntry::MakeEntry(type));
	// Inserting at the top of a segment popup extends that segment. Appending
	// at its bottom must move the next segment's entry point along with it.
	detail::ShiftReferences(line + (prepend_to_segment ? 1 : 0), count, true).Apply(data);
}

inline void Delete(Landstalker::ScriptData& data, std::size_t line)
{
	auto script = data.GetScript();
	const auto count = script->GetScriptLineCount();
	script->DeleteScriptLine(line);
	// References to the removed line now enter its successor, or the previous
	// line when deleting the last row of a non-empty script.
	const auto first = line + 1 == count && line > 0 ? line : line + 1;
	detail::ShiftReferences(first, count, false).Apply(data);
}
}

#endif // _SCRIPT_LINE_EDITS_H_
