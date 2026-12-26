// The stock voice system reads the editor manager's position. On a dedicated
// server that position can stay at the point where the GM opened the editor.
modded class SCR_CameraEditorComponent
{
	protected static const float ATH_VOICE_UPDATE_SECONDS = 0.1;
	protected float m_fATHVoiceUpdate;
	protected SCR_VoNComponent m_ATHRemoteVoice;

	//------------------------------------------------------------------------------------------------
	protected bool ATH_IsGMView(SCR_EditorManagerEntity manager)
	{
		if (!manager || !manager.IsOpened() || manager.IsLimited())
			return false;

		SCR_EditorModeEntity mode = manager.GetCurrentModeEntity();
		return mode && mode == GetOwner() && mode.GetModeType() == EEditorMode.EDIT && !mode.IsLimited();
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnEditorActivateServer()
	{
		super.EOnEditorActivateServer();

		// The host already connects its own editor in SCR_EditorManagerEntity.Open.
		SCR_EditorManagerEntity manager = GetManager();
		if (!ATH_IsGMView(manager) || manager.IsOwner())
			return;

		m_ATHRemoteVoice = SCR_VoNComponent.Cast(manager.FindComponent(SCR_VoNComponent));
		if (m_ATHRemoteVoice)
			m_ATHRemoteVoice.ConnectEditorToVoNSystem(manager.GetPlayerID());
	}

	//------------------------------------------------------------------------------------------------
	protected void ATH_DisconnectRemoteVoice()
	{
		if (!m_ATHRemoteVoice)
			return;

		m_ATHRemoteVoice.DisconnectEditorFromVoNSystem();
		m_ATHRemoteVoice = null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnEditorDeactivateServer()
	{
		ATH_DisconnectRemoteVoice();
		super.EOnEditorDeactivateServer();
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnEditorDeleteServer()
	{
		// Revoking GM access can delete the active mode without deactivating it.
		ATH_DisconnectRemoteVoice();
		super.EOnEditorDeleteServer();
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		super.EOnFrame(owner, timeSlice);
		if (Replication.IsServer() || !m_Camera)
			return;

		m_fATHVoiceUpdate -= timeSlice;
		if (m_fATHVoiceUpdate > 0)
			return;

		m_fATHVoiceUpdate = ATH_VOICE_UPDATE_SECONDS;
		if (ATH_IsGMView(GetManager()))
			Rpc(ATH_RpcAsk_UpdateListener, m_Camera.GetOrigin());
	}

	//------------------------------------------------------------------------------------------------
	// The mode belongs to one player. Recheck it here in case the GM has
	// switched modes or closed the editor since sending the position.
	[RplRpc(RplChannel.Unreliable, RplRcver.Server)]
	protected void ATH_RpcAsk_UpdateListener(vector position)
	{
		SCR_EditorManagerEntity manager = GetManager();
		if (m_ATHRemoteVoice && ATH_IsGMView(manager))
			manager.SetOrigin(position);
	}
}
