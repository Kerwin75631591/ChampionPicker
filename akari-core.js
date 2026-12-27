// Adapted from LeagueAkari bbace18f6990aaa9c43326674d2c8ecce721a205 — Copyright (c) 2026 Hanxven, MIT. See LICENSE-Akari.txt
function getScopedBenchChampions(args) {
  const { subsetChampionList, timer, benchChampions } = args

  if (subsetChampionList.length && timer?.phase === 'BAN_PICK') {
    return subsetChampionList
  }

  return benchChampions.map((c) => c.championId)
}
function getExpectedSwaps(args) {
  const {
    activeGroupConfig,
    benchEnabled,
    scopedBenchChampions,
    assignedPosition,
    currentPickableChampionIds,
    allowSubsetChampionPicks,
    inBanPickPhase,
    subsetChampionList
  } = args

  if (!activeGroupConfig || !benchEnabled || !scopedBenchChampions.length) {
    return null
  }

  const pick = activeGroupConfig.pick.champions[assignedPosition || 'default'] || []

  return pick.map((c) => {
    if (!scopedBenchChampions.includes(c) || !currentPickableChampionIds.has(c)) {
      return { id: c, status: 'unswappable' }
    }

    if (allowSubsetChampionPicks && inBanPickPhase) {
      if (subsetChampionList.includes(c)) {
        return { id: c, status: 'subset-swappable' }
      } else {
        return { id: c, status: 'waiting-on-finalization' }
      }
    } else {
      return { id: c, status: 'swappable' }
    }
  })
}

function choose(session,order,allowed,subsetChampionList){
  const {localPlayerCellId,myTeam,benchEnabled,allowSubsetChampionPicks,timer}=session
  if (!benchEnabled || session.isSpectating || !myTeam) return [null,null]
  const me=myTeam.find((player) => player.cellId === localPlayerCellId)
  const team=me?.team ?? null
  const currentSessionChampionId=me?.championId
  if (!currentSessionChampionId) return [team,null]
  const scopedBenchChampions=getScopedBenchChampions({
    subsetChampionList,timer,benchChampions:session.benchChampions||[]
  })
  const expected=getExpectedSwaps({
    activeGroupConfig:{pick:{champions:{default:order}}},
    benchEnabled, scopedBenchChampions, assignedPosition:null,
    currentPickableChampionIds:new Set(allowed??scopedBenchChampions),
    allowSubsetChampionPicks,inBanPickPhase:timer?.phase==='BAN_PICK',subsetChampionList
  })
  if (!expected) return [team,null]
  const expectedSwapIndex = expected.findIndex(
        (champion) => champion.status === 'subset-swappable' || champion.status === 'swappable'
      )

      if (expectedSwapIndex === -1) {
        return [team,null]
      }

      const currentChampionIndex = expected.findIndex(
        (champion) => champion.id === currentSessionChampionId
      )


  return [team,currentChampionIndex===-1 || expectedSwapIndex<currentChampionIndex ? expected[expectedSwapIndex].id : null]
}
function pending(data){
  if(!data || data.state!=='InProgress')return false
  if(
        (data.playerResponse === 'Declined' || data.playerResponse === 'Accepted'))return false
  return data.playerResponse==='None'
}

if (typeof module !== 'undefined') module.exports = { choose, pending }
