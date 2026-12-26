[ComponentEditorProps(category: "GameScripted/Intel", description: "Component on PlayerController to track collected intel.")]
class ATHENA_PlayerIntelComponentClass : ScriptComponentClass
{
}

class ATHENA_PlayerIntelComponent : ScriptComponent
{
	protected ref array<ref ATHENA_IntelData> m_aCollectedIntel = new array<ref ATHENA_IntelData>();

	// Add Intel locally
	void AddIntelLocal(string title, string type, string description, string method = "Collected", EAthenaIntelShareType shareType = EAthenaIntelShareType.Individual)
	{
		// Avoid duplicates by checking title
		foreach (ATHENA_IntelData intel : m_aCollectedIntel)
		{
			if (intel.m_sTitle == title)
				return;
		}
		
		string timeStr = GetCurrentGameTimeFormatted();
		
		ATHENA_IntelData newIntel = new ATHENA_IntelData(title, type, description, shareType, method, timeStr);
		m_aCollectedIntel.Insert(newIntel);
	}
	
	void MarkIntelAsSharedLocal(string title)
	{
		foreach (ATHENA_IntelData intel : m_aCollectedIntel)
		{
			if (intel.m_sTitle == title)
			{
				intel.m_ShareType = EAthenaIntelShareType.Everyone; // Triggers UI SHARED icon
				return;
			}
		}
	}

	void ShareIntelNearby(string title, string type, string description)
	{
		Print("ATHENA_PlayerIntelComponent: Requesting server to share Intel nearby. Title: " + title, LogLevel.NORMAL);
		Rpc(RpcAsk_ShareIntelNearby, title, type, description);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_ShareIntelNearby(string title, string type, string description)
	{
		IEntity instigatorEntity = PlayerController.Cast(GetOwner()).GetControlledEntity();
		if (!instigatorEntity) 
		{
			Print("ATHENA_PlayerIntelComponent Server: Instigator entity is null!", LogLevel.WARNING);
			return;
		}
		
		vector instigatorPos = instigatorEntity.GetOrigin();
		Print("ATHENA_PlayerIntelComponent Server: Processing ShareIntelNearby request for Title: " + title + " from position: " + instigatorPos.ToString(), LogLevel.NORMAL);

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager) return;
		
		array<int> players = new array<int>();
		playerManager.GetPlayers(players);
		int sharedCount = 0;

		foreach (int playerId : players)
		{
			PlayerController pc = playerManager.GetPlayerController(playerId);
			if (!pc || pc == GetOwner()) continue; // Skip self

			IEntity targetEntity = pc.GetControlledEntity();
			if (!targetEntity) continue;

			float dist = vector.Distance(instigatorPos, targetEntity.GetOrigin());
			if (dist <= 10.0) // 10m radius
			{
				Print("ATHENA_PlayerIntelComponent Server: Player " + playerId + " is in range (" + dist + "m). Sending intel.", LogLevel.NORMAL);
				ATHENA_PlayerIntelComponent targetPic = ATHENA_PlayerIntelComponent.Cast(pc.FindComponent(ATHENA_PlayerIntelComponent));
				if (targetPic)
				{
					targetPic.Rpc(targetPic.RpcDo_ReceiveSharedIntel, title, type, description);
					sharedCount++;
				}
			}
			else
			{
				Print("ATHENA_PlayerIntelComponent Server: Player " + playerId + " is out of range (" + dist + "m).", LogLevel.VERBOSE);
			}
		}
		
		Print("ATHENA_PlayerIntelComponent Server: Shared intel with " + sharedCount + " nearby players.", LogLevel.NORMAL);
	}

	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveSharedIntel(string title, string type, string description)
	{
		Print("ATHENA_PlayerIntelComponent Client: Received shared Intel. Title: " + title, LogLevel.NORMAL);
		AddIntelLocal(title, type, description, "Received", EAthenaIntelShareType.Individual);
		SCR_HintManagerComponent.GetInstance().ShowCustomHint(title, "Intel Shared by Nearby Player", 10.0, false);
	}

	//------------------------------------------------------------------------------------------------
	void NotifyCollectedIntelToOwner(string title, string type, string description, int shareTypeInt, bool isCollector = false, ResourceName endSoundProject = ResourceName.Empty, string endSoundEvent = "", vector endSoundPos = vector.Zero)
	{
		if (Replication.IsServer())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			{
				RpcDo_ReceiveCollectedIntel(title, type, description, shareTypeInt, isCollector, endSoundProject, endSoundEvent, endSoundPos);
				return;
			}
		}

		Rpc(RpcDo_ReceiveCollectedIntel, title, type, description, shareTypeInt, isCollector, endSoundProject, endSoundEvent, endSoundPos);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveCollectedIntel(string title, string type, string description, int shareTypeInt, bool isCollector, ResourceName endSoundProject, string endSoundEvent, vector endSoundPos)
	{
		EAthenaIntelShareType shareType = shareTypeInt;

		if (isCollector)
		{
			if (shareType != EAthenaIntelShareType.Nobody)
			{
				AddIntelLocal(title, type, description, "Collected", shareType);
				Print("ATHENA_PlayerIntelComponent: Added intel '" + title + "' to local collector's component.", LogLevel.NORMAL);
			}

			if (!endSoundProject.IsEmpty() && !endSoundEvent.IsEmpty())
			{
				vector mat[4];
				Math3D.MatrixIdentity4(mat);
				mat[3] = endSoundPos;
				AudioSystem.PlayEvent(endSoundProject, endSoundEvent, mat);
			}

			// Open the Intel Reading Dialog for the player who interacted with the Intel
			ATHENA_IntelPlayerUI.Open(title, type, description);
			return;
		}

		AddIntelLocal(title, type, description, "Received", shareType);

		SCR_HintManagerComponent hintMgr = SCR_HintManagerComponent.GetInstance();
		if (hintMgr)
			hintMgr.ShowCustomHint(title, "Intel Discovered", 10.0, false);

		SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
		if (popup)
			popup.PopupMsg("Intel Discovered", 6.0, title);
	}

	//------------------------------------------------------------------------------------------------
	void NotifyGMPingToOwner(int collectorPlayerId, string playerName, string title, vector pingPos)
	{
		if (Replication.IsServer())
		{
			PlayerController pc = PlayerController.Cast(GetOwner());
			if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
			{
				RpcDo_ReceiveGMPing(collectorPlayerId, playerName, title, pingPos);
				return;
			}
		}

		Rpc(RpcDo_ReceiveGMPing, collectorPlayerId, playerName, title, pingPos);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Owner)]
	protected void RpcDo_ReceiveGMPing(int collectorPlayerId, string playerName, string title, vector pingPos)
	{
		string resolvedName = playerName;
		if (resolvedName.IsEmpty() && GetGame().GetPlayerManager())
			resolvedName = GetGame().GetPlayerManager().GetPlayerName(collectorPlayerId);
		if (resolvedName.IsEmpty())
			resolvedName = "Unknown Player";

		string msg = string.Format("%1 has collected Intel", resolvedName);
		Print("ATHENA_PlayerIntelComponent GM Client: " + msg + " (" + title + ")", LogLevel.NORMAL);

		if (collectorPlayerId > 0)
			SCR_NotificationsComponent.SendLocal(ENotification.EDITOR_PING_PLAYER, pingPos, collectorPlayerId);

		SCR_HintManagerComponent hintMgr = SCR_HintManagerComponent.GetInstance();
		if (hintMgr)
			hintMgr.ShowCustomHint(msg, title, 10.0, false);

		SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
		if (popup)
			popup.PopupMsg(msg, 10.0, title);
	}

	//------------------------------------------------------------------------------------------------
	static Faction GetPlayerFactionServer(int playerId)
	{
		if (playerId <= 0)
			return null;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (playerManager)
		{
			IEntity controlled = playerManager.GetPlayerControlledEntity(playerId);
			if (controlled)
			{
				SCR_ChimeraCharacter char = SCR_ChimeraCharacter.Cast(controlled);
				if (char && char.GetFaction())
					return char.GetFaction();

				FactionAffiliationComponent factionAff = FactionAffiliationComponent.Cast(controlled.FindComponent(FactionAffiliationComponent));
				if (factionAff && factionAff.GetAffiliatedFaction())
					return factionAff.GetAffiliatedFaction();
			}
		}

		SCR_FactionManager factionManager = SCR_FactionManager.Cast(GetGame().GetFactionManager());
		if (factionManager)
			return factionManager.GetPlayerFaction(playerId);

		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void DistributeCollectedIntelServer(
		int sourcePlayerId,
		EAthenaIntelShareType shareType,
		bool pingGM,
		string title,
		string type,
		string description,
		vector pingPos,
		ResourceName endSoundProject = ResourceName.Empty,
		string endSoundEvent = ""
	)
	{
		if (!Replication.IsServer())
			return;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (!playerManager)
			return;

		array<int> players = new array<int>();
		playerManager.GetPlayers(players);

		// 0. Always deliver the Intel dialog and local "Collected" entry to the player who read the Intel
		if (sourcePlayerId > 0)
		{
			PlayerController collectorPc = playerManager.GetPlayerController(sourcePlayerId);
			if (collectorPc)
			{
				ATHENA_PlayerIntelComponent collectorPic = ATHENA_PlayerIntelComponent.Cast(collectorPc.FindComponent(ATHENA_PlayerIntelComponent));
				if (collectorPic)
					collectorPic.NotifyCollectedIntelToOwner(title, type, description, shareType, true, endSoundProject, endSoundEvent, pingPos);
			}
		}

		// 1. Selective ShareType distribution (Nobody and Individual never broadcast to other players)
		if (shareType == EAthenaIntelShareType.Group || shareType == EAthenaIntelShareType.Faction || shareType == EAthenaIntelShareType.Everyone)
		{
			SCR_GroupsManagerComponent groupManager = SCR_GroupsManagerComponent.GetInstance();
			SCR_AIGroup sourceGroup = null;
			if (shareType == EAthenaIntelShareType.Group && groupManager)
				sourceGroup = groupManager.GetPlayerGroup(sourcePlayerId);

			Faction sourceFaction = null;
			if (shareType == EAthenaIntelShareType.Faction)
				sourceFaction = GetPlayerFactionServer(sourcePlayerId);

			foreach (int pid : players)
			{
				// Collector already added it locally as "Collected"
				if (pid == sourcePlayerId)
					continue;

				bool shouldReceive = false;
				if (shareType == EAthenaIntelShareType.Everyone)
				{
					shouldReceive = true;
				}
				else if (shareType == EAthenaIntelShareType.Group)
				{
					if (sourceGroup && groupManager)
					{
						SCR_AIGroup targetGroup = groupManager.GetPlayerGroup(pid);
						shouldReceive = (targetGroup == sourceGroup);
					}
				}
				else if (shareType == EAthenaIntelShareType.Faction)
				{
					if (sourceFaction)
					{
						Faction targetFaction = GetPlayerFactionServer(pid);
						shouldReceive = (targetFaction == sourceFaction);
					}
				}

				if (!shouldReceive)
					continue;

				PlayerController pc = playerManager.GetPlayerController(pid);
				if (!pc)
					continue;

				ATHENA_PlayerIntelComponent targetPic = ATHENA_PlayerIntelComponent.Cast(pc.FindComponent(ATHENA_PlayerIntelComponent));
				if (targetPic)
					targetPic.NotifyCollectedIntelToOwner(title, type, description, shareType);
			}
		}

		// 2. Ping Game Masters if enabled
		if (pingGM)
		{
			string collectorName = playerManager.GetPlayerName(sourcePlayerId);
			if (collectorName.IsEmpty())
				collectorName = "Unknown Player";

			SCR_EditorManagerCore editorCore = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
			if (editorCore && editorCore.Event_OnEditorManagerPing)
			{
				SCR_EditableEntityComponent reporterEntity = SCR_EditableEntityComponent.GetEditableEntity(playerManager.GetPlayerControlledEntity(sourcePlayerId));
				editorCore.Event_OnEditorManagerPing.Invoke(sourcePlayerId, false, reporterEntity, false, pingPos, RplId.Invalid());
			}

			foreach (int pid : players)
			{
				if (!CanPlayerManageIntelServer(pid))
					continue;

				PlayerController pc = playerManager.GetPlayerController(pid);
				if (!pc)
					continue;

				ATHENA_PlayerIntelComponent gmPic = ATHENA_PlayerIntelComponent.Cast(pc.FindComponent(ATHENA_PlayerIntelComponent));
				if (gmPic)
					gmPic.NotifyGMPingToOwner(sourcePlayerId, collectorName, title, pingPos);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Server-side check that a player has Game Master or admin authority to create/edit Intel.
	protected static bool CanPlayerManageIntelServer(int playerId)
	{
		if (playerId <= 0)
			return false;

		PlayerManager playerManager = GetGame().GetPlayerManager();
		if (playerManager)
		{
			if (SCR_Global.IsAdmin(playerId) || playerManager.HasPlayerRole(playerId, EPlayerRole.GAME_MASTER))
				return true;
		}

		SCR_EditorManagerCore editorCore = SCR_EditorManagerCore.Cast(SCR_EditorManagerCore.GetInstance(SCR_EditorManagerCore));
		if (editorCore)
		{
			SCR_EditorManagerEntity editorMgr = editorCore.GetEditorManager(playerId);
			if (editorMgr && !editorMgr.IsLimited())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	// Relay GM "Edit Intel" updates from a client PlayerController to the server
	void RequestUpdateIntelOnServer(
		RplId intelId,
		ResourceName newPrefab,
		string title,
		string intelType,
		string description,
		string actionText,
		int packedFlags
	)
	{
		Rpc(
			RpcAsk_UpdateIntel,
			intelId,
			newPrefab,
			title,
			intelType,
			description,
			actionText,
			packedFlags
		);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_UpdateIntel(
		RplId intelId,
		ResourceName newPrefab,
		string title,
		string intelType,
		string description,
		string actionText,
		int packedFlags
	)
	{
		if (!Replication.IsServer())
			return;

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc || !CanPlayerManageIntelServer(pc.GetPlayerId()))
		{
			Print("ATHENA_PlayerIntelComponent Server: Rejected unauthorized RpcAsk_UpdateIntel request.", LogLevel.WARNING);
			return;
		}

		ATHENA_IntelComponent intelComp = ATHENA_IntelComponent.Cast(Replication.FindItem(intelId));
		if (!intelComp)
		{
			Print("ATHENA_PlayerIntelComponent Server: Could not resolve Intel component for RplId " + intelId, LogLevel.WARNING);
			return;
		}

		intelComp.ServerApplyPackedUpdate(
			newPrefab,
			title,
			intelType,
			description,
			actionText,
			packedFlags
		);
	}

	//------------------------------------------------------------------------------------------------
	// Relay GM "Intel Spawner" creation from a client PlayerController to the server
	void RequestSpawnConfiguredIntelOnServer(
		RplId spawnerId,
		ResourceName prefab,
		string title,
		string intelType,
		string description,
		string actionText,
		int packedFlags
	)
	{
		Rpc(
			RpcAsk_SpawnConfiguredIntel,
			spawnerId,
			prefab,
			title,
			intelType,
			description,
			actionText,
			packedFlags
		);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RpcAsk_SpawnConfiguredIntel(
		RplId spawnerId,
		ResourceName prefab,
		string title,
		string intelType,
		string description,
		string actionText,
		int packedFlags
	)
	{
		if (!Replication.IsServer())
			return;

		PlayerController pc = PlayerController.Cast(GetOwner());
		if (!pc || !CanPlayerManageIntelServer(pc.GetPlayerId()))
		{
			Print("ATHENA_PlayerIntelComponent Server: Rejected unauthorized RpcAsk_SpawnConfiguredIntel request.", LogLevel.WARNING);
			return;
		}

		ATHENA_IntelSpawnerComponent spawnerComp = ATHENA_IntelSpawnerComponent.Cast(Replication.FindItem(spawnerId));
		if (!spawnerComp)
		{
			Print("ATHENA_PlayerIntelComponent Server: Could not resolve IntelSpawner component for RplId " + spawnerId, LogLevel.WARNING);
			return;
		}

		spawnerComp.ServerSpawnConfiguredIntel(
			prefab,
			title,
			intelType,
			description,
			actionText,
			packedFlags
		);
	}

	string GetCurrentGameTimeFormatted()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
		if (!world)
			return "";
			
		TimeAndWeatherManagerEntity timeManager = world.GetTimeAndWeatherManager();
		if (!timeManager)
			return "";

		int year = timeManager.GetYear();
		int month = timeManager.GetMonth();
		int day = timeManager.GetDay();

		int hours, minutes, seconds;
		timeManager.GetHoursMinutesSeconds(hours, minutes, seconds);

		string monthStr = "JAN";
		switch (month)
		{
			case 1: monthStr = "JAN"; break;
			case 2: monthStr = "FEB"; break;
			case 3: monthStr = "MAR"; break;
			case 4: monthStr = "APR"; break;
			case 5: monthStr = "MAY"; break;
			case 6: monthStr = "JUN"; break;
			case 7: monthStr = "JUL"; break;
			case 8: monthStr = "AUG"; break;
			case 9: monthStr = "SEP"; break;
			case 10: monthStr = "OCT"; break;
			case 11: monthStr = "NOV"; break;
			case 12: monthStr = "DEC"; break;
		}

		string dayStr = day.ToString();
		if (day < 10) dayStr = "0" + dayStr;

		string yearStr = year.ToString();
		if (yearStr.Length() >= 2)
			yearStr = yearStr.Substring(yearStr.Length() - 2, 2);

		string hourStr = hours.ToString();
		if (hours < 10) hourStr = "0" + hourStr;

		string minStr = minutes.ToString();
		if (minutes < 10) minStr = "0" + minStr;

		return string.Format("%1%2%3 %4%5 Local", dayStr, monthStr, yearStr, hourStr, minStr);
	}
	
	// Get all intel for UI
	array<ref ATHENA_IntelData> GetCollectedIntel()
	{
		return m_aCollectedIntel;
	}

	// -------------------------------------------------------------------------
	// PERSISTENCE HOOKS (Currently unused, ready for future expansion)
	// -------------------------------------------------------------------------
	
	bool OnSave(ScriptBitWriter writer)
	{
		// To be implemented later for reconnects
		return true;
	}
	
	bool OnLoad(ScriptBitReader reader)
	{
		// To be implemented later for reconnects
		return true;
	}

	// -------------------------------------------------------------------------
	// MAP TOOLBAR INTEGRATION
	// -------------------------------------------------------------------------

	[Attribute("{092FA51684BDBF6D}UI/Textures/Map/Map_Tools/Tool_Marker_UI.imageset", UIWidgets.ResourcePickerThumbnail, desc: "Map toolbar icon imageset", params: "imageset")]
	protected ResourceName m_sIconImageset;

	[Attribute("Marker", UIWidgets.EditBox, desc: "Name of the quad within the imageset")]
	protected string m_sIconName;

	protected SCR_MapToolEntry m_IntelToolEntry;

	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}

	override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);
		
		// Wait a bit to ensure map system is ready and player is initialized
		GetGame().GetCallqueue().CallLater(RegisterMapHook, 1000, false);
	}

	protected void RegisterMapHook()
	{
		// Only register on the local player's controller
		PlayerController pc = PlayerController.Cast(GetOwner());
		if (pc && pc.GetPlayerId() == SCR_PlayerController.GetLocalPlayerId())
		{
			if (SCR_MapEntity.GetOnMapOpen())
				SCR_MapEntity.GetOnMapOpen().Insert(OnMapOpen);
		}
	}

	protected void OnMapOpen(MapConfiguration config)
	{
		SCR_MapEntity mapEnt = SCR_MapEntity.GetMapInstance();
		if (!mapEnt) return;

		SCR_MapToolMenuUI toolMenu = SCR_MapToolMenuUI.Cast(mapEnt.GetMapUIComponent(SCR_MapToolMenuUI));
		if (toolMenu)
		{
			// Prevent duplicates when map is reopened
			array<ref SCR_MapToolEntry> entries = toolMenu.GetMenuEntries();
			if (entries)
			{
				foreach (SCR_MapToolEntry entry : entries)
				{
					if (entry == m_IntelToolEntry)
						return; // Already registered
				}
			}

			// 100 is sort priority
			m_IntelToolEntry = toolMenu.RegisterToolMenuEntry(m_sIconImageset, m_sIconName, 100);
			if (m_IntelToolEntry)
			{
				m_IntelToolEntry.m_OnClick.Insert(OnIntelButtonClicked);
			}
		}
	}

	protected void OnIntelButtonClicked()
	{
		ATHENA_IntelListDialogUI.OpenIntelList();
	}

	// Static helper to get the local player's intel component
	static ATHENA_PlayerIntelComponent GetLocalInstance()
	{
		PlayerController pc = GetGame().GetPlayerController();
		if (!pc) return null;
		
		return ATHENA_PlayerIntelComponent.Cast(pc.FindComponent(ATHENA_PlayerIntelComponent));
	}
}
