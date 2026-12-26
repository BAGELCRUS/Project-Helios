// Only loaded with the ATHENA voice change. The position probe also runs on vanilla.
modded class SCR_CameraEditorComponent
{
	override protected void EOnEditorDeleteServer()
	{
		bool attached = m_ATHRemoteVoice != null;
		super.EOnEditorDeleteServer();
		if (attached && !m_ATHRemoteVoice)
			Print("[GM voice] released on removal");
	}
}
