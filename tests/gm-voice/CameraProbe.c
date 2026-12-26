// Loaded only in the runner's temporary copy of ATHENA. No microphone required.
modded class SCR_VoNComponent
{
	void ATH_SampleListener(int playerId)
	{
		IEntity listener = GetActiveEditorEntity(playerId);
		if (listener)
			PrintFormat("[GM voice] listener=%1", listener.GetOrigin());
		else
			Print("[GM voice] closed");
	}
}

modded class SCR_EditorManagerEntity
{
	protected int m_iATHStep;
	protected float m_fATHElapsed;

	override void PostInitServer()
	{
		super.PostInitServer();
		if (!System.IsCLIParam("athVoiceTest"))
			return;

		AddEditorModes(EEditorModeAccess.BASE, EEditorMode.EDIT);
		GetGame().GetCallqueue().CallLater(ATH_Sample, 200, true);
	}

	protected void ATH_Sample()
	{
		if (GetGame().GetPlayerManager().GetPlayerControlledEntity(GetPlayerID()))
			Print("[GM voice] unexpected character");

		SCR_VoNComponent voice = SCR_VoNComponent.Cast(FindComponent(SCR_VoNComponent));
		voice.ATH_SampleListener(GetPlayerID());
		if (IsOpened() && GetOrigin()[0] == 2200 && FindModeEntity(EEditorMode.EDIT))
		{
			Print("[GM voice] revoking edit");
			RemoveEditorModes(EEditorModeAccess.BASE, EEditorMode.EDIT);
		}
	}

	override void EOnFrame(IEntity owner, float timeSlice)
	{
		super.EOnFrame(owner, timeSlice);
		if (!System.IsCLIParam("athVoiceTest") || IsInTransition() || IsLimited() || m_iATHStep >= 6)
			return;

		// Hold each stop long enough for several independent server samples.
		m_fATHElapsed += timeSlice;
		if (m_fATHElapsed < 2)
			return;

		if (!IsOpened())
		{
			if (GetCurrentMode() != EEditorMode.EDIT)
				SetCurrentMode(EEditorMode.EDIT);
			else if (CanOpen())
				Open(false);
			return;
		}

		SCR_ManualCamera camera = SCR_CameraEditorComponent.GetCameraInstance();
		if (!camera)
			return;

		m_fATHElapsed = 0;
		m_iATHStep++;
		if (m_iATHStep == 3 || m_iATHStep == 5)
			Close();
		else
		{
			vector mat[4];
			camera.GetWorldTransform(mat);
			mat[3] = Vector(1000 + 200 * m_iATHStep, 160, 1850);
			camera.SetWorldTransform(mat);
			PrintFormat("[GM voice] camera=%1", camera.GetOrigin());
		}
	}
}
