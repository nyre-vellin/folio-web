import React, { createContext, useContext, useMemo } from 'react';

export interface EditorBridgeContextValue {
  renderInlineDatabase: (databaseId: string) => React.ReactNode;
}

const EditorBridgeContext = createContext<EditorBridgeContextValue>({
  renderInlineDatabase: () => null,
});

export const EditorBridgeProvider: React.FC<{
  renderInlineDatabase: (databaseId: string) => React.ReactNode;
  children: React.ReactNode;
}> = ({ renderInlineDatabase, children }) => {
  const value = useMemo(() => ({ renderInlineDatabase }), [renderInlineDatabase]);
  return (
    <EditorBridgeContext.Provider value={value}>
      {children}
    </EditorBridgeContext.Provider>
  );
};

export function useEditorBridge(): EditorBridgeContextValue {
  return useContext(EditorBridgeContext);
}
