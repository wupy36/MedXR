import type * as React from 'react';
export type IconName = 'check' | 'cross' | 'alert' | 'alertFilled' | 'info' | 'hand' | 'target';
export interface IconProps { name: IconName; size?: number }
export declare function Icon(props: IconProps): React.ReactElement;
export interface ButtonProps extends React.ButtonHTMLAttributes<HTMLButtonElement> { variant?: 'primary' | 'secondary' | 'danger'; icon?: IconName; /** Force the ray-hover look (previews). */ hover?: boolean }
export declare function Button(props: ButtonProps): React.ReactElement;
export interface StepCardProps { module?: string; step: number; total: number; title: string; children?: React.ReactNode; actions?: React.ReactNode }
export declare function StepCard(props: StepCardProps): React.ReactElement;
export interface SnapTargetProps { state?: 'ghost' | 'held' | 'near' | 'placed' | 'wrong'; label: string; hint?: string }
export declare function SnapTarget(props: SnapTargetProps): React.ReactElement;
export interface VitalReadoutProps { label: string; value: string | number; unit: string; setpoint?: string | number; state?: 'normal' | 'changed' | 'confirmed' | 'alarm' }
export declare function VitalReadout(props: VitalReadoutProps): React.ReactElement;
export interface WaveformProps { channel?: 'pressure' | 'flow'; label?: string; unit?: string; width?: number; height?: number; breaths?: number; inspFraction?: number }
export declare function Waveform(props: WaveformProps): React.ReactElement;
export interface AlarmBannerProps { priority?: 'high' | 'medium' | 'low'; title: string; children?: React.ReactNode }
export declare function AlarmBanner(props: AlarmBannerProps): React.ReactElement;
declare global { interface Window { MedXR: { Button: typeof Button; StepCard: typeof StepCard; SnapTarget: typeof SnapTarget; VitalReadout: typeof VitalReadout; Waveform: typeof Waveform; AlarmBanner: typeof AlarmBanner; Icon: typeof Icon } } }
