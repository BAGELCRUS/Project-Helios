class ATHENA_IntelWorldAction : ScriptedUserAction
{
	protected ATHENA_IntelComponent m_IntelComp;

	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_IntelComp = ATHENA_IntelComponent.Cast(pOwnerEntity.FindComponent(ATHENA_IntelComponent));
		
		// Note: SetActionDuration() causes a compile error in this context.
		// Instead, we dynamically scale the duration by overriding GetActionProgressScript.
		// The prefab MUST have a Duration > 0 (e.g., 1.0) for it to be treated as a continuous action.
	}



	protected bool m_bStartSoundPlayed = false;
	protected AudioHandle m_AudioHandle = AudioHandle.Invalid;

	protected void PlayOrLoopStartSound()
	{
		if (!m_IntelComp)
			return;

		ResourceName soundProject = m_IntelComp.GetActionSound();
		string soundEventStart = m_IntelComp.GetActionSoundEventStart();
		if (soundProject.IsEmpty() || soundEventStart.IsEmpty())
			return;

		IEntity owner = GetOwner();
		if (!owner)
			return;

		if (m_AudioHandle == AudioHandle.Invalid || !AudioSystem.IsSoundPlayed(m_AudioHandle))
		{
			vector mat[4];
			owner.GetTransform(mat);
			m_AudioHandle = AudioSystem.PlayEvent(soundProject, soundEventStart, mat);
		}
	}

	protected void StopActionSound()
	{
		if (m_AudioHandle != AudioHandle.Invalid)
		{
			AudioSystem.TerminateSound(m_AudioHandle);
			m_AudioHandle = AudioHandle.Invalid;
		}
		m_bStartSoundPlayed = false;
	}

	override void OnActionStart(IEntity pUserEntity)
	{
		if (m_IntelComp)
		{
			m_bStartSoundPlayed = true;
			PlayOrLoopStartSound();
		}
	}

	override void OnActionCanceled(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		StopActionSound();
	}

	override void PerformContinuousAction(IEntity pOwnerEntity, IEntity pUserEntity, float timeSlice)
	{
		if (m_bStartSoundPlayed)
			PlayOrLoopStartSound();
	}

	override float GetActionProgressScript(float fProgress, float timeSlice)
	{
		if (m_bStartSoundPlayed)
			PlayOrLoopStartSound();

		if (m_IntelComp)
		{
			float desiredDuration = m_IntelComp.GetActionDuration();
			float prefabDuration = GetActionDuration();
			
			// Scale the time slice so it completes in exactly `desiredDuration` seconds
			if (desiredDuration > 0 && prefabDuration > 0)
			{
				return fProgress + ((timeSlice / desiredDuration) * prefabDuration);
			}
		}
		
		return fProgress + timeSlice;
	}

	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		StopActionSound();

		if (!m_IntelComp)
		{
			Print("ATHENA_IntelWorldAction: No ATHENA_IntelComponent found on entity!", LogLevel.ERROR);
			return;
		}

		string title = m_IntelComp.GetTitle();
		string type = m_IntelComp.GetType();
		string description = m_IntelComp.GetDescription();
		EAthenaIntelShareType shareType = m_IntelComp.GetShareType();
		bool pingGM = m_IntelComp.ShouldPingGM();
		
		// Check if we are the local player who interacted
		PlayerController pc = GetGame().GetPlayerController();
		bool isLocalPlayer = false;
		if (pc && pc.GetControlledEntity() == pUserEntity)
			isLocalPlayer = true;

		if (isLocalPlayer)
		{
			// Play END sound if configured
			ResourceName soundProject = m_IntelComp.GetActionSound();
			string soundEventEnd = m_IntelComp.GetActionSoundEventEnd();
			if (!soundProject.IsEmpty() && !soundEventEnd.IsEmpty())
			{
				vector mat[4];
				pOwnerEntity.GetTransform(mat);
				AudioSystem.PlayEvent(soundProject, soundEventEnd, mat);
			}

			// In offline/singleplayer without replication, open the dialog and add intel directly
			if (!Replication.IsRunning())
			{
				ATHENA_PlayerIntelComponent pic = ATHENA_PlayerIntelComponent.GetLocalInstance();
				if (pic && shareType != EAthenaIntelShareType.Nobody)
				{
					pic.AddIntelLocal(title, type, description, "Collected", shareType);
				}

				ATHENA_IntelPlayerUI.Open(title, type, description);
			}
		}

		if (Replication.IsServer())
		{
			int playerId = GetGame().GetPlayerManager().GetPlayerIdFromControlledEntity(pUserEntity);
			vector pingPos = vector.Zero;
			if (pOwnerEntity)
				pingPos = pOwnerEntity.GetOrigin();
			else if (pUserEntity)
				pingPos = pUserEntity.GetOrigin();

			// Distribute collector Intel dialog, shared intel (Group / Faction / Everyone), and GM Ping
			// authoritatively from the server via PlayerController-owned ATHENA_PlayerIntelComponent instances.
			ATHENA_PlayerIntelComponent.DistributeCollectedIntelServer(
				playerId,
				shareType,
				pingGM,
				title,
				type,
				description,
				pingPos,
				m_IntelComp.GetActionSound(),
				m_IntelComp.GetActionSoundEventEnd()
			);

			// Handle Deletion
			if (m_IntelComp.ShouldDeleteOnCompletion())
			{
				m_IntelComp.DeleteIntelEntity();
			}
		}
	}

	override bool GetActionNameScript(out string outName)
	{
		if (m_IntelComp)
			outName = m_IntelComp.GetActionText();
		else
			outName = "Read Intel";
		
		return true;
	}

	override bool CanBeShownScript(IEntity user)
	{
		return true;
	}

	override bool CanBePerformedScript(IEntity user)
	{
		return true;
	}
	
	override bool HasLocalEffectOnlyScript()
	{
		// Returning false means PerformAction runs on the Client who interacted AND the Server.
		// This is required so the Server can handle deleting the entity.
		return false; 
	}

	override bool CanBroadcastScript()
	{
		// Do not broadcast PerformAction to other clients; the server handles selective distribution.
		return false;
	}
}
