"""Only the former side panels used these resources. b_ok, s2, s3, tcs and small lamps stay."""
names = ['m_'+k for k in 'eco ast x1 x2 drv spt nil'.split()]
names += ['cp_stby','cp_link','cp_live','lbl_kmh','lbl_pwr','lbl_bat']
names += ['lamp_'+k+'_'+str(i) for k in ['position','low','high','fog'] for i in range(2)]
names += ['b_'+c+'_'+k for c in ('mid','low') for k in list('0123456789')+['pct']]
retired={'skin/asuka_os/'+k+'.png' for k in names}
assert len(retired)==43
