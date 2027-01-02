# Changed (2027-01-02, a stream asks no Google server)

- A WebRTC stream looked up its public address at `stun.l.google.com`, also when `stunServers` was empty. Now it asks nobody
  unless the configuration names a server. Viewers in the same network notice nothing. To stream across networks, set
  `"stunServers": ["stun://your-server:3478"]`.
