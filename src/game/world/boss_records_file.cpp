#include "boss_records_file.hpp"

#include <core/progression/boss_records.hpp>
#include <game/common/safe_guard.hpp>

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace
{
const char * const RECORDS_PATH = "user://boss_records.txt";
}

bool BossRecordsFile::read(BossRecords & records)
{
  return N58::safe_call_or("BossRecordsFile::read", false, [&]() {
    if (!FileAccess::file_exists(RECORDS_PATH))
    {
      records.clear();
      return false;
    }
    const String text = FileAccess::get_file_as_string(RECORDS_PATH);
    if (records.from_text(text.utf8().get_data()))
    {
      if (records.deduplicate_by_boss())
        write(records);
      return true;
    }
    UtilityFunctions::push_warning("Could not parse boss records file; starting empty.");
    records.clear();
    return false;
  });
}

bool BossRecordsFile::write(const BossRecords & records)
{
  return N58::safe_call_or("BossRecordsFile::write", false, [&]() {
    const String temp = String(RECORDS_PATH) + String(".tmp");
    Ref<FileAccess> file = FileAccess::open(temp, FileAccess::WRITE);
    if (file.is_null())
      return false;
    file->store_string(String::utf8(records.to_text().c_str()));
    file->close();
    if (DirAccess::rename_absolute(temp, RECORDS_PATH) == OK)
      return true;
    Ref<FileAccess> direct = FileAccess::open(RECORDS_PATH, FileAccess::WRITE);
    if (direct.is_null())
      return false;
    direct->store_string(String::utf8(records.to_text().c_str()));
    direct->close();
    return true;
  });
}

int BossRecordsFile::record_victory(const char * boss_id, const char * player_name,
                                    float duration_sec, int damage_taken, int deaths)
{
  return N58::safe_call_or("BossRecordsFile::record_victory", -1, [&]() {
    BossRecords records;
    read(records);
    records.deduplicate_by_boss();
    const int rank = records.upsert_best(
      boss_id != nullptr ? boss_id : "silbon",
      player_name != nullptr ? player_name : "Sin nombre",
      duration_sec,
      damage_taken,
      deaths);
    write(records);
    return rank;
  });
}
