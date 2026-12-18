#pragma once

class BossRecords;

namespace BossRecordsFile
{
bool read(BossRecords & records);
bool write(const BossRecords & records);
int record_victory(const char * boss_id, const char * player_name,
                   float duration_sec, int damage_taken, int deaths);
}
