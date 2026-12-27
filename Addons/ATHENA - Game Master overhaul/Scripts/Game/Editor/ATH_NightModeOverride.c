//------------------------------------------------------------------------------------------------
//! ATH_NightModeOverride
//! Athena - Game Master Overhaul
//!
//! Overrides the vanilla SCR_NightModeGameModeComponent to make the
//! "Brighter" GM toolbar setting slightly brighter ONLY for the local Game Master.
//! Vanilla default: EV 2  →  Athena GM override: EV 4
//------------------------------------------------------------------------------------------------

modded class SCR_NightModeGameModeComponent : SCR_BaseGameModeComponent
{
	protected int m_iATHOriginalEVValueNightMode = 2;
	protected bool m_bATHOriginalEVCaptured;
	protected int m_iPreviousTargetEV = -1;

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_iATHOriginalEVValueNightMode = m_iEVValueNightMode;
		m_bATHOriginalEVCaptured = true;
		m_iPreviousTargetEV = m_iEVValueNightMode;

		super.EOnInit(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		if (!m_bATHOriginalEVCaptured)
		{
			m_iATHOriginalEVValueNightMode = m_iEVValueNightMode;
			m_bATHOriginalEVCaptured = true;
			m_iPreviousTargetEV = m_iEVValueNightMode;
		}

		// Preserve the scenario's authored night-mode EV outside local GM brighter mode.
		int desiredEV = m_iATHOriginalEVValueNightMode;
		if (IsLocalEditorNightModeEnabled())
		{
			desiredEV = Math.Max(4, m_iATHOriginalEVValueNightMode);
		}

		// If the target EV state changed, update the internal variable and force a recalculation
		if (m_iPreviousTargetEV != desiredEV)
		{
			m_iEVValueNightMode = desiredEV;
			m_iPreviousTargetEV = desiredEV;

			// Force a recalculation by invalidating the alpha so the vanilla lerp updates immediately
			m_fNightModeAlpha = -1;
		}

		// Let vanilla handle the actual application of EV and sun tracking
		super.EOnFrame(owner, timeSlice);
	}
}
